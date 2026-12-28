// HEVC Decoder C API implementation

#include "wasm/hevc_api.h"
#include "decoding/decoder.h"
#include "common/types.h"

#include <climits>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <vector>

struct HEVCDecoder {
    hevc::Decoder decoder;
    std::vector<hevc::Picture*> output;   // batch mode
    std::vector<hevc::Picture*> drained;  // incremental mode
    std::vector<hevc::SuppressedPicture> suppressed;  // pending PicOutputFlag = 0
    const hevc::SPS* last_sps = nullptr;
};

extern "C" {

const char* hevc_frame_layout(void) {
    // Built from offsetof on first use, so the five readers that walk HEVCFrame
    // in the module's memory follow the binary they are talking to instead of
    // carrying their own copy of the offsets (#370). Thirteen fields and the
    // size take under 300 bytes; the buffer holds about forty fields. Writing
    // it twice, were two threads to race here, writes the same bytes.
    static char layout[1024];
    if (layout[0] == '\0') {
        snprintf(layout, sizeof(layout),
                 "y:%zu,cb:%zu,cr:%zu,width:%zu,height:%zu,stride_y:%zu,"
                 "stride_c:%zu,chroma_width:%zu,chroma_height:%zu,"
                 "bit_depth:%zu,poc:%zu,cvs_id:%zu,bytes_per_sample:%zu,"
                 "_size:%zu",
                 offsetof(HEVCFrame, y), offsetof(HEVCFrame, cb),
                 offsetof(HEVCFrame, cr), offsetof(HEVCFrame, width),
                 offsetof(HEVCFrame, height), offsetof(HEVCFrame, stride_y),
                 offsetof(HEVCFrame, stride_c), offsetof(HEVCFrame, chroma_width),
                 offsetof(HEVCFrame, chroma_height), offsetof(HEVCFrame, bit_depth),
                 offsetof(HEVCFrame, poc), offsetof(HEVCFrame, cvs_id),
                 offsetof(HEVCFrame, bytes_per_sample), sizeof(HEVCFrame));
    }
    return layout;
}

HEVCDecoder* hevc_decoder_create(void) {
    return new (std::nothrow) HEVCDecoder();
}

void hevc_decoder_destroy(HEVCDecoder* dec) {
    delete dec;
}

int hevc_decoder_decode(HEVCDecoder* dec, const uint8_t* data, size_t size) {
    if (!dec || !data || size == 0) return HEVC_ERROR;

    try {
        auto status = dec->decoder.decode(data, size);
        if (status != hevc::DecodeStatus::OK) return HEVC_ERROR;

        dec->output = dec->decoder.output_pictures();
        return HEVC_OK;
    } catch (...) {
        // Catch C++ exceptions (e.g. BitstreamReader read past end on multi-slice)
        // Still return partial results if any frames were decoded
        dec->output = dec->decoder.output_pictures();
        return dec->output.empty() ? HEVC_ERROR : HEVC_OK;
    }
}

int hevc_decoder_get_frame_count(HEVCDecoder* dec) {
    if (!dec) return 0;
    return static_cast<int>(dec->output.size());
}

// Plane pointers at the given sample offsets, in the picture's storage type
static void set_planes(const hevc::Picture& pic, int y_offset, int c_offset, HEVCFrame* frame) {
    if (pic.eight_bit) {
        frame->y  = pic.plane<uint8_t>(0) + y_offset;
        frame->cb = pic.plane<uint8_t>(1) + c_offset;
        frame->cr = pic.plane<uint8_t>(2) + c_offset;
        frame->bytes_per_sample = 1;
    } else {
        frame->y  = pic.plane<uint16_t>(0) + y_offset;
        frame->cb = pic.plane<uint16_t>(1) + c_offset;
        frame->cr = pic.plane<uint16_t>(2) + c_offset;
        frame->bytes_per_sample = 2;
    }
}

int hevc_decoder_get_frame(HEVCDecoder* dec, int index, HEVCFrame* frame) {
    if (!dec || !frame || index < 0 || index >= static_cast<int>(dec->output.size()))
        return HEVC_ERROR;

    const auto* pic = dec->output[index];
    int sub_w = hevc::SubWidthC(pic->chroma_format);
    int sub_h = hevc::SubHeightC(pic->chroma_format);

    // Cropped dimensions
    int crop_w = pic->pic_width_in_luma - pic->conf_win_left - pic->conf_win_right;
    int crop_h = pic->pic_height_in_luma - pic->conf_win_top - pic->conf_win_bottom;

    // Plane pointers offset by conformance window
    int y_offset = pic->conf_win_top * pic->stride[0] + pic->conf_win_left;
    int c_offset = (pic->conf_win_top / sub_h) * pic->stride[1] +
                   (pic->conf_win_left / sub_w);

    set_planes(*pic, y_offset, c_offset, frame);
    frame->width = crop_w;
    frame->height = crop_h;
    frame->stride_y = pic->stride[0];
    frame->stride_c = pic->stride[1];
    frame->chroma_width = crop_w / sub_w;
    frame->chroma_height = crop_h / sub_h;
    frame->bit_depth = pic->bit_depth_luma;
    frame->poc = pic->poc;
    frame->cvs_id = pic->cvs_id;

    return HEVC_OK;
}

// --- Incremental API ---

int hevc_decoder_feed(HEVCDecoder* dec, const uint8_t* data, size_t size) {
    if (!dec || !data || size == 0) return HEVC_ERROR;

    try {
        auto status = dec->decoder.feed(data, size);
        return (status == hevc::DecodeStatus::OK) ? HEVC_OK : HEVC_ERROR;
    } catch (...) {
        return HEVC_ERROR;
    }
}

int hevc_decoder_drain(HEVCDecoder* dec, int* count) {
    if (!dec || !count) return HEVC_ERROR;

    try {
        dec->drained = dec->decoder.drain();
        *count = static_cast<int>(dec->drained.size());
        return HEVC_OK;
    } catch (...) {
        *count = 0;
        return HEVC_ERROR;
    }
}

int hevc_decoder_get_drained_frame(HEVCDecoder* dec, int index, HEVCFrame* frame) {
    if (!dec || !frame || index < 0 || index >= static_cast<int>(dec->drained.size()))
        return HEVC_ERROR;

    const auto* pic = dec->drained[index];
    int sub_w = hevc::SubWidthC(pic->chroma_format);
    int sub_h = hevc::SubHeightC(pic->chroma_format);

    int crop_w = pic->pic_width_in_luma - pic->conf_win_left - pic->conf_win_right;
    int crop_h = pic->pic_height_in_luma - pic->conf_win_top - pic->conf_win_bottom;

    int y_offset = pic->conf_win_top * pic->stride[0] + pic->conf_win_left;
    int c_offset = (pic->conf_win_top / sub_h) * pic->stride[1] +
                   (pic->conf_win_left / sub_w);

    set_planes(*pic, y_offset, c_offset, frame);
    frame->width = crop_w;
    frame->height = crop_h;
    frame->stride_y = pic->stride[0];
    frame->stride_c = pic->stride[1];
    frame->chroma_width = crop_w / sub_w;
    frame->chroma_height = crop_h / sub_h;
    frame->bit_depth = pic->bit_depth_luma;
    frame->poc = pic->poc;
    frame->cvs_id = pic->cvs_id;

    return HEVC_OK;
}

int hevc_decoder_flush(HEVCDecoder* dec) {
    if (!dec) return HEVC_ERROR;

    try {
        dec->drained = dec->decoder.flush();
        return HEVC_OK;
    } catch (...) {
        return HEVC_ERROR;
    }
}

int hevc_decoder_get_suppressed_picture_count(HEVCDecoder* dec) {
    if (!dec) return 0;
    // Buffer the list here: the count and the copy are two calls, and
    // Decoder::take_suppressed_pictures() empties its own list.
    auto fresh = dec->decoder.take_suppressed_pictures();
    dec->suppressed.insert(dec->suppressed.end(), fresh.begin(), fresh.end());
    return static_cast<int>(dec->suppressed.size());
}

int hevc_decoder_take_suppressed_pictures(HEVCDecoder* dec, int32_t* out, int max) {
    if (!dec || !out || max < 0) return HEVC_ERROR;

    auto fresh = dec->decoder.take_suppressed_pictures();
    dec->suppressed.insert(dec->suppressed.end(), fresh.begin(), fresh.end());

    const int count = static_cast<int>(dec->suppressed.size());
    if (max < count) return HEVC_ERROR;

    // Two int32_t per picture: cvs_id then poc, in decode order
    for (int i = 0; i < count; i++) {
        out[2 * i]     = dec->suppressed[i].cvs_id;
        out[2 * i + 1] = dec->suppressed[i].poc;
    }
    dec->suppressed.clear();
    return count;
}

int hevc_decoder_get_dropped_picture_count(HEVCDecoder* dec) {
    if (!dec) return 0;
    const uint64_t n = dec->decoder.dropped_pictures();
    return n > static_cast<uint64_t>(INT_MAX) ? INT_MAX : static_cast<int>(n);
}

int hevc_decoder_get_info(HEVCDecoder* dec, HEVCStreamInfo* info) {
    if (!dec || !info || dec->output.empty()) return HEVC_ERROR;

    const auto* pic = dec->output[0];
    info->width = pic->pic_width_in_luma - pic->conf_win_left - pic->conf_win_right;
    info->height = pic->pic_height_in_luma - pic->conf_win_top - pic->conf_win_bottom;
    info->bit_depth = pic->bit_depth_luma;
    info->chroma_format = static_cast<int>(pic->chroma_format);
    info->profile = 0;
    info->level = 0;

    return HEVC_OK;
}

} // extern "C"
