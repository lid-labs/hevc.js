// HEVC Decoder C API — for embedding and WASM bindings
// Pure C interface wrapping the C++ Decoder

#ifndef HEVC_API_H
#define HEVC_API_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Opaque decoder handle
typedef struct HEVCDecoder HEVCDecoder;

// Decoded frame — planes point into decoder-owned memory (valid until next decode call)
typedef struct {
    const void* y;         // Luma plane: uint8_t or uint16_t samples, see bytes_per_sample
    const void* cb;        // Chroma Cb plane
    const void* cr;        // Chroma Cr plane
    int width;             // Luma width (after conformance window crop)
    int height;            // Luma height (after conformance window crop)
    int stride_y;          // Luma stride (in samples)
    int stride_c;          // Chroma stride (in samples)
    int chroma_width;      // Chroma plane width
    int chroma_height;     // Chroma plane height
    int bit_depth;         // Bit depth (8 or 10)
    int poc;               // Picture Order Count (display order within a CVS)
    int cvs_id;            // Coded video sequence, incremented at each IRAP that
                           // opens one: IDR, BLA, or a CRA first in the stream
                           // or after an end-of-sequence NAL.
                           // POC restarts there, so display order is
                           // (cvs_id, poc), not poc alone.
    int bytes_per_sample;  // 1 when luma and chroma are both 8-bit, else 2
} HEVCFrame;

// Stream info — available after first frame is decoded
typedef struct {
    int width;             // Luma width
    int height;            // Luma height
    int bit_depth;         // Bit depth (8 or 10)
    int chroma_format;     // 0=mono, 1=4:2:0, 2=4:2:2, 3=4:4:4
    int profile;           // Profile IDC (1=Main, 2=Main10)
    int level;             // Level IDC (e.g. 93 = Level 3.1)
} HEVCStreamInfo;

// Return codes
#define HEVC_OK             0
#define HEVC_ERROR         -1
#define HEVC_NEED_MORE     -2

// Create a decoder instance
HEVCDecoder* hevc_decoder_create(void);

// Destroy a decoder instance
void hevc_decoder_destroy(HEVCDecoder* dec);

// Feed a complete bitstream and decode all pictures
// Returns HEVC_OK on success, HEVC_ERROR on failure
int hevc_decoder_decode(HEVCDecoder* dec, const uint8_t* data, size_t size);

// Get number of decoded frames available
int hevc_decoder_get_frame_count(HEVCDecoder* dec);

// Get a decoded frame by index (0-based, display order)
// Returns HEVC_OK and fills frame, or HEVC_ERROR if index out of range
// Frame data is valid until decoder is destroyed or next decode call
int hevc_decoder_get_frame(HEVCDecoder* dec, int index, HEVCFrame* frame);

// Get stream info (available after decode)
// Returns HEVC_OK on success, HEVC_ERROR if no stream decoded yet
int hevc_decoder_get_info(HEVCDecoder* dec, HEVCStreamInfo* info);

// Where each field of HEVCFrame sits, as "name:offset,...,_size:N" with the
// field names of the struct above. A reader that walks a frame in the module's
// memory asks for this instead of carrying its own copy of the offsets: there
// are five such readers and three of them ship unbundled, so a shared module is
// not an option and the duplication was by construction (#370). The string is
// owned by the module and valid for its lifetime.
const char* hevc_frame_layout(void);

// --- Incremental API (streaming) ---

// Feed a chunk of data (one or more complete NAL units with start codes)
// The decoder accumulates parameter sets and decodes pictures incrementally.
// Returns HEVC_OK on success, HEVC_ERROR on failure
int hevc_decoder_feed(HEVCDecoder* dec, const uint8_t* data, size_t size);

// Drain newly output-ready pictures (§C.5.2 bumping process)
// Outputs pictures in display order, only when ready per DPB constraints.
// Returns HEVC_OK and sets *count to the number of available frames.
int hevc_decoder_drain(HEVCDecoder* dec, int* count);

// Get a drained frame by index (0 to count-1, valid until next feed/drain call)
int hevc_decoder_get_drained_frame(HEVCDecoder* dec, int index, HEVCFrame* frame);

// Flush all remaining pictures from the DPB (call at end of stream)
// After flush, drain to get the remaining frames.
int hevc_decoder_flush(HEVCDecoder* dec);

// Number of pictures decoded since the last
// hevc_decoder_take_suppressed_pictures that will never be output: their
// PicOutputFlag was 0 (§C.3.1, §8.1), or a new sequence emptied them from the
// DPB without output (NoOutputOfPriorPicsFlag, §C.5.2.2).
int hevc_decoder_get_suppressed_picture_count(HEVCDecoder* dec);

// Copy those pictures as (cvs_id, poc) pairs, in decode order, into
// out[0..2*max-1], and clear the list. `max` counts pictures, so `out` must
// hold twice as many int32_t. Returns the number of pictures written, or
// HEVC_ERROR when out is null or max is smaller than the count — nothing is
// dropped, so read the count first.
int hevc_decoder_take_suppressed_pictures(HEVCDecoder* dec, int32_t* out, int max);

// Pictures dropped since the decoder was created: a picture that fails to
// decode is dropped, and so are the pictures after it until the next IRAP
// picture, while the rest of the buffer is decoded. decode and feed fail only
// when a call decoded no picture and dropped at least one. Dropped pictures
// are not reported as suppressed: a caller that maps frames onto per-sample
// timestamps feeds one access unit per call, where each one fails. Saturates
// at INT_MAX.
int hevc_decoder_get_dropped_picture_count(HEVCDecoder* dec);

#ifdef __cplusplus
}
#endif

#endif // HEVC_API_H
