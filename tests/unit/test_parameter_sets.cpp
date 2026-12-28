#include <gtest/gtest.h>
#include <fstream>
#include <string>
#include <vector>

#include "bitstream/bitstream_reader.h"
#include "bitstream/nal_unit.h"
#include "syntax/parameter_sets.h"

using namespace hevc;

#ifndef FIXTURES_DIR
#define FIXTURES_DIR "tests/conformance/fixtures"
#endif

static std::string fixture(const char* name) {
    return std::string(FIXTURES_DIR) + "/" + name;
}

// Helper: read a file into a byte vector
static std::vector<uint8_t> read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return {};
    auto size = file.tellg();
    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(static_cast<size_t>(size));
    file.read(reinterpret_cast<char*>(data.data()), size);
    return data;
}

// Helper: parse a bitstream file into NALs and process parameter sets
static bool setup_from_file(const std::string& path, ParameterSetManager& mgr, std::vector<NalUnit>& nals) {
    auto data = read_file(path);
    if (data.empty()) return false;
    NalParser parser;
    nals = parser.parse(data.data(), data.size());
    for (const auto& nal : nals) {
        if (nal.header.nal_unit_type == NalUnitType::VPS_NUT ||
            nal.header.nal_unit_type == NalUnitType::SPS_NUT ||
            nal.header.nal_unit_type == NalUnitType::PPS_NUT) {
            mgr.process_nal(nal);
        }
    }
    return true;
}

// ---- ProfileTierLevel tests ----

TEST(ProfileTierLevel, ParseMainProfile) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("toy_qp30.265"), mgr, nals));

    const SPS* sps = mgr.get_sps(0);
    ASSERT_NE(sps, nullptr);
    EXPECT_EQ(sps->profile_tier_level.general_profile_idc, 3);
    EXPECT_EQ(sps->profile_tier_level.general_tier_flag, false);
    EXPECT_EQ(sps->profile_tier_level.general_level_idc, 30);
}

// ---- VPS tests ----

TEST(VPS, ParseToy) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("toy_qp30.265"), mgr, nals));

    const VPS* vps = mgr.get_vps(0);
    ASSERT_NE(vps, nullptr);
    EXPECT_EQ(vps->vps_video_parameter_set_id, 0);
    EXPECT_EQ(vps->vps_max_layers_minus1, 0);
    EXPECT_EQ(vps->vps_max_sub_layers_minus1, 0);
    EXPECT_TRUE(vps->vps_temporal_id_nesting_flag);
}

// ---- SPS tests ----

TEST(SPS, ParseDimensions64x64) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("toy_qp30.265"), mgr, nals));

    const SPS* sps = mgr.get_sps(0);
    ASSERT_NE(sps, nullptr);
    EXPECT_EQ(sps->pic_width_in_luma_samples, 64u);
    EXPECT_EQ(sps->pic_height_in_luma_samples, 64u);
    EXPECT_EQ(sps->chroma_format_idc, 1u);
    EXPECT_EQ(sps->BitDepthY, 8);
    EXPECT_EQ(sps->BitDepthC, 8);
}

TEST(SPS, DerivedValues) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("toy_qp30.265"), mgr, nals));

    const SPS* sps = mgr.get_sps(0);
    ASSERT_NE(sps, nullptr);

    EXPECT_EQ(sps->ChromaArrayType, 1);
    EXPECT_EQ(sps->QpBdOffsetY, 0);
    EXPECT_EQ(sps->QpBdOffsetC, 0);
    EXPECT_EQ(sps->CtbSizeY, 32);
    EXPECT_EQ(sps->MinCbSizeY, 16);
    EXPECT_EQ(sps->PicWidthInCtbsY, 2);
    EXPECT_EQ(sps->PicHeightInCtbsY, 2);
    EXPECT_EQ(sps->PicSizeInCtbsY, 4);
    EXPECT_GT(sps->MaxPicOrderCntLsb, 0);
    EXPECT_EQ(sps->SubWidthC, 2);
    EXPECT_EQ(sps->SubHeightC, 2);
}

TEST(SPS, ParseQCIF) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("p_qcif_10f.265"), mgr, nals));

    const SPS* sps = mgr.get_sps(0);
    ASSERT_NE(sps, nullptr);
    EXPECT_EQ(sps->pic_width_in_luma_samples, 176u);
    EXPECT_EQ(sps->pic_height_in_luma_samples, 144u);
    EXPECT_EQ(sps->CtbSizeY, 64);
    EXPECT_EQ(sps->PicWidthInCtbsY, 3);
    EXPECT_EQ(sps->PicHeightInCtbsY, 3);
    EXPECT_EQ(sps->MinCbSizeY, 8);
}

TEST(SPS, Parse1080p) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("bbb1080_50f.265"), mgr, nals));

    const SPS* sps = mgr.get_sps(0);
    ASSERT_NE(sps, nullptr);
    EXPECT_EQ(sps->pic_width_in_luma_samples, 1920u);
    EXPECT_EQ(sps->pic_height_in_luma_samples, 1088u);
    EXPECT_EQ(sps->profile_tier_level.general_profile_idc, 1);
    EXPECT_EQ(sps->profile_tier_level.general_level_idc, 120);
    EXPECT_TRUE(sps->conformance_window_flag);
    EXPECT_EQ(sps->conf_win_bottom_offset, 4u);
    EXPECT_TRUE(sps->scaling_list_enabled_flag);
    EXPECT_TRUE(sps->sample_adaptive_offset_enabled_flag);
}

TEST(SPS, ShortTermRPS) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("bbb1080_50f.265"), mgr, nals));

    const SPS* sps = mgr.get_sps(0);
    ASSERT_NE(sps, nullptr);
    EXPECT_EQ(sps->num_short_term_ref_pic_sets, 4u);
    EXPECT_EQ(sps->st_ref_pic_sets[0].NumNegativePics, 4u);
    EXPECT_EQ(sps->st_ref_pic_sets[0].NumPositivePics, 0u);
    EXPECT_EQ(sps->st_ref_pic_sets[1].NumNegativePics, 1u);
}

// ---- PPS tests ----

TEST(PPS, ParseToy) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("toy_qp30.265"), mgr, nals));

    const PPS* pps = mgr.get_pps(0);
    ASSERT_NE(pps, nullptr);
    EXPECT_EQ(pps->pps_pic_parameter_set_id, 0u);
    EXPECT_EQ(pps->pps_seq_parameter_set_id, 0u);
    EXPECT_TRUE(pps->pps_deblocking_filter_disabled_flag);
    EXPECT_FALSE(pps->tiles_enabled_flag);
}

TEST(PPS, TileScanNoTiles) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("toy_qp30.265"), mgr, nals));

    const PPS* pps = mgr.get_pps(0);
    const SPS* sps = mgr.get_sps(0);
    ASSERT_NE(pps, nullptr);
    ASSERT_NE(sps, nullptr);

    EXPECT_EQ(static_cast<int>(pps->CtbAddrRsToTs.size()), sps->PicSizeInCtbsY);
    for (int i = 0; i < sps->PicSizeInCtbsY; i++) {
        EXPECT_EQ(pps->CtbAddrRsToTs[i], i);
        EXPECT_EQ(pps->CtbAddrTsToRs[i], i);
        EXPECT_EQ(pps->TileId[i], 0);
    }
}

TEST(PPS, WPP) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("bbb1080_50f.265"), mgr, nals));

    const PPS* pps = mgr.get_pps(0);
    ASSERT_NE(pps, nullptr);
    EXPECT_TRUE(pps->entropy_coding_sync_enabled_flag);
    EXPECT_FALSE(pps->tiles_enabled_flag);
}

// ---- Slice Header tests ----

TEST(SliceHeader, ParseIDRSlice) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("toy_qp30.265"), mgr, nals));

    for (const auto& nal : nals) {
        if (is_vcl(nal.header.nal_unit_type)) {
            SliceHeader sh;
            ASSERT_TRUE(mgr.parse_slice_header(sh, nal));
            EXPECT_TRUE(sh.first_slice_segment_in_pic_flag);
            EXPECT_EQ(sh.slice_type, SliceType::I);
            EXPECT_EQ(sh.slice_pic_order_cnt_lsb, 0u);
            EXPECT_EQ(sh.SliceQpY, 27);
            EXPECT_FALSE(sh.dependent_slice_segment_flag);
            break;
        }
    }
}

TEST(SliceHeader, ParsePSlice) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("p_qcif_10f.265"), mgr, nals));

    int p_count = 0;
    for (const auto& nal : nals) {
        if (is_vcl(nal.header.nal_unit_type)) {
            SliceHeader sh;
            ASSERT_TRUE(mgr.parse_slice_header(sh, nal));
            if (sh.slice_type == SliceType::P) {
                p_count++;
                EXPECT_GT(sh.slice_pic_order_cnt_lsb, 0u);
                EXPECT_GE(sh.MaxNumMergeCand, 1);
                EXPECT_LE(sh.MaxNumMergeCand, 5);
            }
        }
    }
    EXPECT_GT(p_count, 0);
}

TEST(SliceHeader, ParseAllSlicesB) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("b_qcif_10f.265"), mgr, nals));

    int slice_count = 0;
    for (const auto& nal : nals) {
        if (is_vcl(nal.header.nal_unit_type)) {
            SliceHeader sh;
            ASSERT_TRUE(mgr.parse_slice_header(sh, nal));
            slice_count++;
        }
    }
    EXPECT_EQ(slice_count, 10);
}

TEST(SliceHeader, ParseAllSlices1080p) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("bbb1080_50f.265"), mgr, nals));

    int slice_count = 0;
    for (const auto& nal : nals) {
        if (is_vcl(nal.header.nal_unit_type)) {
            SliceHeader sh;
            ASSERT_TRUE(mgr.parse_slice_header(sh, nal));
            slice_count++;
            if (slice_count == 1) {
                EXPECT_EQ(sh.num_entry_point_offsets, 33u);
            }
        }
    }
    EXPECT_EQ(slice_count, 50);
}

TEST(SliceHeader, ParseAllSlices4K) {
    ParameterSetManager mgr;
    std::vector<NalUnit> nals;
    ASSERT_TRUE(setup_from_file(fixture("bbb4k_25f.265"), mgr, nals));

    int slice_count = 0;
    for (const auto& nal : nals) {
        if (is_vcl(nal.header.nal_unit_type)) {
            SliceHeader sh;
            ASSERT_TRUE(mgr.parse_slice_header(sh, nal));
            slice_count++;
        }
    }
    EXPECT_EQ(slice_count, 25);
}

// ---- ScalingListData tests ----

TEST(ScalingListData, DefaultValues) {
    ScalingListData sld;
    sld.set_defaults();

    for (int i = 0; i < 16; i++) {
        EXPECT_EQ(sld.scaling_list[0][0][i], 16);
    }
    EXPECT_EQ(sld.scaling_list[1][0][0], 16);
    EXPECT_EQ(sld.scaling_list[1][0][63], 115);
    EXPECT_EQ(sld.scaling_list[1][3][63], 91);
    EXPECT_EQ(sld.scaling_list_dc[0][0], 16);
    EXPECT_EQ(sld.scaling_list_dc[1][0], 16);
}

// ---- SPS validation tests (malicious bitstreams) ----

// Minimal bit writer to craft SPS RBSP payloads in-memory
class BitWriter {
public:
    void put_bit(int b) {
        cur_ = static_cast<uint8_t>((cur_ << 1) | (b & 1));
        if (++nbits_ == 8) { bytes_.push_back(cur_); cur_ = 0; nbits_ = 0; }
    }
    void put_bits(uint32_t v, int n) {
        for (int i = n - 1; i >= 0; i--) put_bit((v >> i) & 1);
    }
    void put_ue(uint32_t v) {
        uint64_t vp1 = static_cast<uint64_t>(v) + 1;
        int len = 0;
        while ((vp1 >> len) > 1) len++;
        put_bits(0, len);
        for (int i = len; i >= 0; i--) put_bit(static_cast<int>((vp1 >> i) & 1));
    }
    void put_se(int32_t v) {
        put_ue(v > 0 ? 2 * static_cast<uint32_t>(v) - 1 : 2 * static_cast<uint32_t>(-v));
    }
    std::vector<uint8_t> finish() {
        put_bit(1);                       // rbsp_stop_one_bit
        while (nbits_ != 0) put_bit(0);   // byte alignment
        return bytes_;
    }
private:
    std::vector<uint8_t> bytes_;
    uint8_t cur_ = 0;
    int nbits_ = 0;
};

struct SpsFields {
    uint32_t max_sub_layers_minus1 = 0;
    uint32_t chroma_format_idc = 1;
    uint32_t width = 64;
    uint32_t height = 64;
    uint32_t log2_min_cb_minus3 = 0;   // MinCbSizeY = 8
    uint32_t log2_diff_cb = 3;         // CtbSizeY = 64
    uint32_t num_st_rps = 0;
    bool long_term_present = false;
    uint32_t num_lt_sps = 0;
    bool vui_with_hrd = false;
    uint32_t max_dec_pic_buffering_minus1 = 1;
    uint32_t max_num_reorder_pics = 0;
};

// Mirrors the exact read order of SPS::parse for a Main-profile SPS
static std::vector<uint8_t> build_sps_rbsp(const SpsFields& f) {
    BitWriter w;
    w.put_bits(0, 4);                       // sps_video_parameter_set_id
    w.put_bits(f.max_sub_layers_minus1, 3);
    w.put_bit(1);                           // sps_temporal_id_nesting_flag
    // profile_tier_level(1, 0): Main profile, all-zero constraint bits
    w.put_bits(0, 2);                       // general_profile_space
    w.put_bit(0);                           // general_tier_flag
    w.put_bits(1, 5);                       // general_profile_idc = Main
    w.put_bits(0, 32);                      // compatibility flags
    w.put_bits(0, 4);                       // progressive/interlaced/non_packed/frame_only
    w.put_bits(0, 32);
    w.put_bits(0, 11);                      // reserved 43 bits
    w.put_bit(0);                           // inbld
    w.put_bits(120, 8);                     // general_level_idc
    w.put_ue(0);                            // sps_seq_parameter_set_id
    w.put_ue(f.chroma_format_idc);
    if (f.chroma_format_idc == 3) w.put_bit(0);
    w.put_ue(f.width);
    w.put_ue(f.height);
    w.put_bit(0);                           // conformance_window_flag
    w.put_ue(0);                            // bit_depth_luma_minus8
    w.put_ue(0);                            // bit_depth_chroma_minus8
    w.put_ue(4);                            // log2_max_pic_order_cnt_lsb_minus4
    w.put_bit(1);                           // sps_sub_layer_ordering_info_present_flag
    w.put_ue(f.max_dec_pic_buffering_minus1);  // ordering info, layer 0
    w.put_ue(f.max_num_reorder_pics);
    w.put_ue(0);                            // max_latency_increase_plus1
    w.put_ue(f.log2_min_cb_minus3);
    w.put_ue(f.log2_diff_cb);
    w.put_ue(0);                            // log2_min_luma_transform_block_size_minus2
    w.put_ue(3);                            // log2_diff_max_min_luma_transform_block_size
    w.put_ue(0); w.put_ue(0);               // max_transform_hierarchy_depth inter/intra
    w.put_bit(0);                           // scaling_list_enabled_flag
    w.put_bit(0); w.put_bit(0);             // amp, sao
    w.put_bit(0);                           // pcm_enabled_flag
    w.put_ue(f.num_st_rps);
    for (uint32_t i = 0; i < f.num_st_rps; i++) {
        if (i != 0) w.put_bit(0);           // inter_ref_pic_set_prediction_flag
        w.put_ue(1); w.put_ue(0);           // 1 negative pic, 0 positive
        w.put_ue(0); w.put_bit(1);          // delta_poc_s0_minus1, used flag
    }
    w.put_bit(f.long_term_present ? 1 : 0);
    if (f.long_term_present) {
        w.put_ue(f.num_lt_sps);
        for (uint32_t i = 0; i < f.num_lt_sps; i++) {
            w.put_bits(0, 8);               // lt_ref_pic_poc_lsb_sps (8 bits)
            w.put_bit(0);                   // used_by_curr_pic_lt_sps_flag
        }
    }
    w.put_bit(0);                           // sps_temporal_mvp_enabled_flag
    w.put_bit(0);                           // strong_intra_smoothing_enabled_flag
    w.put_bit(f.vui_with_hrd ? 1 : 0);      // vui_parameters_present_flag
    if (f.vui_with_hrd) {
        w.put_bits(0, 8);                   // aspect_ratio .. default_display_window flags
        w.put_bit(1);                       // vui_timing_info_present_flag
        w.put_bits(1001, 32);               // vui_num_units_in_tick
        w.put_bits(30000, 32);              // vui_time_scale
        w.put_bit(0);                       // vui_poc_proportional_to_timing_flag
        w.put_bit(1);                       // vui_hrd_parameters_present_flag
        // hrd_parameters(1, 0): NAL and VCL HRD, one CPB. The all-ones fields
        // are what a parser that stops here would read as range extension flags.
        w.put_bit(1); w.put_bit(1);         // nal/vcl_hrd_parameters_present_flag
        w.put_bit(0);                       // sub_pic_hrd_params_present_flag
        w.put_bits(15, 4); w.put_bits(15, 4);  // bit_rate_scale, cpb_size_scale
        w.put_bits(31, 5); w.put_bits(31, 5); w.put_bits(31, 5);  // delay lengths
        w.put_bit(0);                       // fixed_pic_rate_general_flag
        w.put_bit(0);                       // fixed_pic_rate_within_cvs_flag
        w.put_bit(0);                       // low_delay_hrd_flag
        w.put_ue(0);                        // cpb_cnt_minus1
        for (int l = 0; l < 2; l++) {       // NAL then VCL sub_layer_hrd_parameters
            w.put_ue(9999); w.put_ue(9999); w.put_bit(1);
        }
        w.put_bit(0);                       // bitstream_restriction_flag
    }
    w.put_bit(0);                           // sps_extension_present_flag
    return w.finish();
}

static bool parse_sps_bytes(const std::vector<uint8_t>& rbsp, SPS& sps) {
    BitstreamReader bs(rbsp.data(), rbsp.size());
    return sps.parse(bs);
}

TEST(SPSValidation, AcceptsMinimalValidSps) {
    SPS sps;
    ASSERT_TRUE(parse_sps_bytes(build_sps_rbsp(SpsFields{}), sps));
    EXPECT_EQ(sps.pic_width_in_luma_samples, 64u);
    EXPECT_EQ(sps.pic_height_in_luma_samples, 64u);
    EXPECT_EQ(sps.CtbSizeY, 64);
    EXPECT_EQ(sps.MinCbSizeY, 8);
}

TEST(SPSValidation, AcceptsValidSpsWithRpsAndLongTerm) {
    SpsFields f;
    f.num_st_rps = 2;
    f.long_term_present = true;
    f.num_lt_sps = 2;
    SPS sps;
    ASSERT_TRUE(parse_sps_bytes(build_sps_rbsp(f), sps));
    EXPECT_EQ(sps.num_short_term_ref_pic_sets, 2u);
    EXPECT_EQ(sps.num_long_term_ref_pics_sps, 2u);
}

// hrd_parameters() sits in the middle of the VUI and the SPS goes on after it:
// a parser that stopped there read sps_extension_present_flag and the range
// extension flags out of the HRD fields.
TEST(SPSValidation, ReadsThroughHrdParametersInVui) {
    SpsFields f;
    f.vui_with_hrd = true;
    SPS sps;
    ASSERT_TRUE(parse_sps_bytes(build_sps_rbsp(f), sps));
    EXPECT_TRUE(sps.vui_parameters_present_flag);
    EXPECT_FALSE(sps.intra_smoothing_disabled_flag);
    EXPECT_FALSE(sps.cabac_bypass_alignment_enabled_flag);
}

TEST(SPSValidation, RejectsOversizedWidth) {
    SpsFields f;
    f.width = 100000;  // > Sqrt(MaxLumaPs * 8) = 16888
    SPS sps;
    EXPECT_FALSE(parse_sps_bytes(build_sps_rbsp(f), sps));
}

TEST(SPSValidation, RejectsOversizedPictureArea) {
    SpsFields f;
    f.width = 16384;   // each dimension legal, area > MaxLumaPs (level 6.2)
    f.height = 8192;
    SPS sps;
    EXPECT_FALSE(parse_sps_bytes(build_sps_rbsp(f), sps));
}

TEST(SPSValidation, RejectsZeroDimensions) {
    SpsFields f;
    f.width = 0;
    SPS sps;
    EXPECT_FALSE(parse_sps_bytes(build_sps_rbsp(f), sps));
}

TEST(SPSValidation, RejectsNonMultipleOfMinCb) {
    SpsFields f;
    f.width = 65;      // MinCbSizeY = 8
    SPS sps;
    EXPECT_FALSE(parse_sps_bytes(build_sps_rbsp(f), sps));
}

TEST(SPSValidation, RejectsTooManySubLayers) {
    SpsFields f;
    f.max_sub_layers_minus1 = 7;  // spec range 0..6; would overflow sub_layer_ordering[7]
    SPS sps;
    EXPECT_FALSE(parse_sps_bytes(build_sps_rbsp(f), sps));
}

TEST(SPSValidation, RejectsInvalidChromaFormat) {
    SpsFields f;
    f.chroma_format_idc = 4;
    SPS sps;
    EXPECT_FALSE(parse_sps_bytes(build_sps_rbsp(f), sps));
}

TEST(SPSValidation, RejectsOversizedCtb) {
    SpsFields f;
    f.log2_min_cb_minus3 = 1;  // MinCb = 16, CTB would be 128 (log2 = 7)
    f.log2_diff_cb = 3;
    SPS sps;
    EXPECT_FALSE(parse_sps_bytes(build_sps_rbsp(f), sps));
}

TEST(SPSValidation, RejectsTooManyShortTermRps) {
    SpsFields f;
    f.num_st_rps = 65;  // spec range 0..64
    SPS sps;
    EXPECT_FALSE(parse_sps_bytes(build_sps_rbsp(f), sps));
}

TEST(SPSValidation, RejectsTooManyLongTermRefs) {
    SpsFields f;
    f.long_term_present = true;
    f.num_lt_sps = 33;  // spec range 0..32; would overflow lt_ref_pic_poc_lsb_sps[32]
    SPS sps;
    EXPECT_FALSE(parse_sps_bytes(build_sps_rbsp(f), sps));
}

// Parse a builder-crafted SPS into a ready-to-use struct for slice header tests
static SPS make_sps(const SpsFields& f) {
    SPS sps;
    auto bytes = build_sps_rbsp(f);
    BitstreamReader bs(bytes.data(), bytes.size());
    EXPECT_TRUE(sps.parse(bs));
    return sps;
}

TEST(SliceHeaderValidation, RejectsSegmentAddressOutOfRange) {
    SpsFields f;
    f.width = 176;   // 3x3 CTBs of 64 → PicSizeInCtbsY = 9, address read as 4 bits
    f.height = 144;
    SPS sps = make_sps(f);
    PPS pps{};
    BitWriter w;
    w.put_bit(0);       // first_slice_segment_in_pic_flag
    w.put_ue(0);        // slice_pic_parameter_set_id
    w.put_bits(12, 4);  // slice_segment_address = 12 ≥ 9
    auto bytes = w.finish();
    BitstreamReader bs(bytes.data(), bytes.size());
    SliceHeader sh;
    EXPECT_FALSE(sh.parse(bs, sps, pps, NalUnitType::TRAIL_R, 0));
}

TEST(SliceHeaderValidation, RejectsSpsRpsFlagWithNoSets) {
    SPS sps = make_sps(SpsFields{});  // num_short_term_ref_pic_sets = 0
    PPS pps{};
    BitWriter w;
    w.put_bit(1);       // first_slice_segment_in_pic_flag
    w.put_ue(0);        // slice_pic_parameter_set_id
    w.put_ue(2);        // slice_type = I
    w.put_bits(0, 8);   // slice_pic_order_cnt_lsb (log2_max_poc_lsb = 8)
    w.put_bit(1);       // short_term_ref_pic_set_sps_flag — but the SPS has 0 sets
    auto bytes = w.finish();
    BitstreamReader bs(bytes.data(), bytes.size());
    SliceHeader sh;
    EXPECT_FALSE(sh.parse(bs, sps, pps, NalUnitType::TRAIL_R, 0));
}

TEST(SliceHeaderValidation, RejectsOversizedNumRefIdx) {
    SpsFields f;
    f.num_st_rps = 1;
    SPS sps = make_sps(f);
    PPS pps{};
    BitWriter w;
    w.put_bit(1);       // first_slice_segment_in_pic_flag
    w.put_ue(0);        // slice_pic_parameter_set_id
    w.put_ue(1);        // slice_type = P
    w.put_bits(0, 8);   // slice_pic_order_cnt_lsb
    w.put_bit(1);       // short_term_ref_pic_set_sps_flag → idx = 0 (single set)
    w.put_bit(1);       // num_ref_idx_active_override_flag
    w.put_ue(100);      // num_ref_idx_l0_active_minus1 — spec range 0..14
    auto bytes = w.finish();
    BitstreamReader bs(bytes.data(), bytes.size());
    SliceHeader sh;
    EXPECT_FALSE(sh.parse(bs, sps, pps, NalUnitType::TRAIL_R, 0));
}

TEST(SliceHeaderValidation, RejectsOversizedLongTermCounts) {
    SpsFields f;
    f.num_st_rps = 1;
    f.long_term_present = true;
    f.num_lt_sps = 2;
    SPS sps = make_sps(f);
    PPS pps{};
    BitWriter w;
    w.put_bit(1);       // first_slice_segment_in_pic_flag
    w.put_ue(0);        // slice_pic_parameter_set_id
    w.put_ue(2);        // slice_type = I
    w.put_bits(0, 8);   // slice_pic_order_cnt_lsb
    w.put_bit(1);       // short_term_ref_pic_set_sps_flag → idx = 0
    w.put_ue(3);        // num_long_term_sps — SPS only defines 2
    w.put_ue(0);        // num_long_term_pics
    auto bytes = w.finish();
    BitstreamReader bs(bytes.data(), bytes.size());
    SliceHeader sh;
    EXPECT_FALSE(sh.parse(bs, sps, pps, NalUnitType::TRAIL_R, 0));
}

TEST(SliceHeaderValidation, RejectsOversizedEntryPointCount) {
    SPS sps = make_sps(SpsFields{});  // 64x64 → PicSizeInCtbsY = 1
    PPS pps{};
    pps.entropy_coding_sync_enabled_flag = true;  // WPP → entry points present
    BitWriter w;
    w.put_bit(1);       // first_slice_segment_in_pic_flag
    w.put_bit(0);       // no_output_of_prior_pics_flag (IRAP)
    w.put_ue(0);        // slice_pic_parameter_set_id
    w.put_ue(2);        // slice_type = I
    w.put_ue(0);        // slice_qp_delta (se) — IDR skips POC/RPS
    w.put_ue(4000000);  // num_entry_point_offsets — would resize() unbounded
    auto bytes = w.finish();
    BitstreamReader bs(bytes.data(), bytes.size());
    SliceHeader sh;
    EXPECT_FALSE(sh.parse(bs, sps, pps, NalUnitType::IDR_W_RADL, 0));
}

TEST(ShortTermRPSValidation, RejectsOversizedNegativeCount) {
    BitWriter w;
    w.put_ue(1000);  // num_negative_pics — arrays hold 16 entries
    w.put_ue(0);     // num_positive_pics
    auto bytes = w.finish();
    BitstreamReader bs(bytes.data(), bytes.size());
    ShortTermRefPicSet rps;
    EXPECT_FALSE(rps.parse(bs, 0, 0, {}));
}

TEST(ShortTermRPSValidation, RejectsOutOfRangeDeltaIdx) {
    BitWriter w;
    w.put_bit(1);    // inter_ref_pic_set_prediction_flag
    w.put_ue(5);     // delta_idx_minus1 — must be < stRpsIdx (1)
    auto bytes = w.finish();
    BitstreamReader bs(bytes.data(), bytes.size());
    std::vector<ShortTermRefPicSet> prev(1);
    ShortTermRefPicSet rps;
    EXPECT_FALSE(rps.parse(bs, 1, 1, prev));
}

// ---- Edge case conformance tests ----

TEST(SliceHeader, ParseConformanceEdgeCases) {
    const std::string bitstreams[] = {
        fixture("i_64x64_qp22.265"),
        fixture("i_64x64_deblock.265"),
        fixture("i_64x64_sao.265"),
        fixture("i_64x64_full.265"),
        fixture("full_qcif_10f.265"),
    };

    for (const auto& path : bitstreams) {
        ParameterSetManager mgr;
        std::vector<NalUnit> nals;
        if (!setup_from_file(path, mgr, nals)) {
            continue;
        }

        for (const auto& nal : nals) {
            if (is_vcl(nal.header.nal_unit_type)) {
                SliceHeader sh;
                EXPECT_TRUE(mgr.parse_slice_header(sh, nal))
                    << "Failed to parse slice in " << path;
            }
        }
    }
}

// 4:2:2 and 4:4:4 reach inter chroma prediction with buffers sized for 4:2:0:
// coding_tree.cpp hands perform_inter_prediction an int16_t[32*32] while
// nSamples is (cbSize/SubWidthC) * (cbSize/SubHeightC) — 2048 at 4:2:2 and 4096
// at 4:4:4 for a 64x64 CB. Rejecting the SPS is what keeps that unreachable.
TEST(SPSValidation, RejectsUnsupportedChromaFormats) {
    for (uint32_t idc : {2u, 3u}) {
        SpsFields f;
        f.chroma_format_idc = idc;
        SPS sps;
        EXPECT_FALSE(parse_sps_bytes(build_sps_rbsp(f), sps))
            << "chroma_format_idc=" << idc;
    }
}

TEST(SPSValidation, AcceptsMonochromeAnd420) {
    for (uint32_t idc : {0u, 1u}) {
        SpsFields f;
        f.chroma_format_idc = idc;
        SPS sps;
        EXPECT_TRUE(parse_sps_bytes(build_sps_rbsp(f), sps))
            << "chroma_format_idc=" << idc;
    }
}

// ---- Scaling list validation (§7.4.5 ranges) ----

static bool parse_scaling_list_bytes(const std::vector<uint8_t>& bytes) {
    BitstreamReader bs(bytes.data(), bytes.size());
    ScalingListData sld;
    return sld.parse(bs);
}

// Every matrix copied from the one before it: the largest valid delta at each matrixId
TEST(ScalingListValidation, AcceptsCopyFromEarlierMatrices) {
    BitWriter w;
    for (int sizeId = 0; sizeId < 4; sizeId++) {
        int step = (sizeId == 3) ? 3 : 1;
        for (int matrixId = 0; matrixId < 6; matrixId += step) {
            w.put_bit(0);                                     // scaling_list_pred_mode_flag
            w.put_ue(static_cast<uint32_t>(matrixId / step)); // scaling_list_pred_matrix_id_delta
        }
    }
    EXPECT_TRUE(parse_scaling_list_bytes(w.finish()));
}

TEST(ScalingListValidation, RejectsPredMatrixIdDeltaBeyondMatrixId) {
    BitWriter w;
    w.put_bit(0);    // scaling_list_pred_mode_flag, sizeId 0, matrixId 0
    w.put_ue(1);     // scaling_list_pred_matrix_id_delta — must be 0 here
    EXPECT_FALSE(parse_scaling_list_bytes(w.finish()));
}

// A delta that wraps negative once cast to int would point past the last matrix
TEST(ScalingListValidation, RejectsHugePredMatrixIdDelta) {
    BitWriter w;
    w.put_bit(0);
    w.put_ue(0xFFFFFFFEu);
    EXPECT_FALSE(parse_scaling_list_bytes(w.finish()));
}

TEST(ScalingListValidation, RejectsOutOfRangeDeltaCoef) {
    BitWriter w;
    w.put_bit(1);    // scaling_list_pred_mode_flag, sizeId 0, matrixId 0
    w.put_se(128);   // scaling_list_delta_coef — must be in -128..127
    EXPECT_FALSE(parse_scaling_list_bytes(w.finish()));
}

TEST(ScalingListValidation, RejectsOutOfRangeDcCoef) {
    BitWriter w;
    // sizeId 0 and 1: copy defaults
    for (int k = 0; k < 12; k++) {
        w.put_bit(0);
        w.put_ue(0);
    }
    w.put_bit(1);    // scaling_list_pred_mode_flag, sizeId 2, matrixId 0
    w.put_se(-8);    // scaling_list_dc_coef_minus8 — must be in -7..247
    EXPECT_FALSE(parse_scaling_list_bytes(w.finish()));
}

// ---- PPS and slice header range validation (§7.4.3.3.1, §7.4.7) ----
// Each field below indexes a table, sizes a buffer or feeds a shift once
// parsed: out of range, it read or wrote outside them.

struct PpsFields {
    int32_t init_qp_minus26 = 0;
    bool cu_qp_delta = false;
    uint32_t diff_cu_qp_delta_depth = 0;
    int32_t cb_qp_offset = 0;
    int32_t cr_qp_offset = 0;
    bool tiles = false;
    uint32_t tile_cols_minus1 = 0;
    uint32_t tile_rows_minus1 = 0;
    bool uniform = true;
    std::vector<uint32_t> col_width_minus1;
    std::vector<uint32_t> row_height_minus1;
    bool deblock_control = false;
    int32_t beta_offset_div2 = 0;
    int32_t tc_offset_div2 = 0;
    uint32_t log2_parallel_merge_level_minus2 = 0;
};

// Mirrors the read order of PPS::parse
static std::vector<uint8_t> build_pps_rbsp(const PpsFields& f) {
    BitWriter w;
    w.put_ue(0); w.put_ue(0);               // pps id, sps id
    w.put_bit(0); w.put_bit(0);             // dependent slices, output_flag_present
    w.put_bits(0, 3);                       // num_extra_slice_header_bits
    w.put_bit(0); w.put_bit(0);             // sign data hiding, cabac_init_present
    w.put_ue(0); w.put_ue(0);               // num_ref_idx defaults
    w.put_se(f.init_qp_minus26);
    w.put_bit(0); w.put_bit(0);             // constrained intra, transform skip
    w.put_bit(f.cu_qp_delta ? 1 : 0);
    if (f.cu_qp_delta) w.put_ue(f.diff_cu_qp_delta_depth);
    w.put_se(f.cb_qp_offset); w.put_se(f.cr_qp_offset);
    w.put_bit(0);                           // slice chroma qp offsets present
    w.put_bit(0); w.put_bit(0); w.put_bit(0);  // weighted pred/bipred, transquant bypass
    w.put_bit(f.tiles ? 1 : 0);
    w.put_bit(0);                           // entropy_coding_sync
    if (f.tiles) {
        w.put_ue(f.tile_cols_minus1); w.put_ue(f.tile_rows_minus1);
        w.put_bit(f.uniform ? 1 : 0);
        if (!f.uniform) {
            for (uint32_t v : f.col_width_minus1) w.put_ue(v);
            for (uint32_t v : f.row_height_minus1) w.put_ue(v);
        }
        w.put_bit(1);                       // loop_filter_across_tiles
    }
    w.put_bit(1);                           // loop_filter_across_slices
    w.put_bit(f.deblock_control ? 1 : 0);
    if (f.deblock_control) {
        w.put_bit(0); w.put_bit(0);         // override enabled, disabled
        w.put_se(f.beta_offset_div2); w.put_se(f.tc_offset_div2);
    }
    w.put_bit(0); w.put_bit(0);             // scaling list, lists modification
    w.put_ue(f.log2_parallel_merge_level_minus2);
    w.put_bit(0); w.put_bit(0);             // header extension, pps extension
    return w.finish();
}

static bool parse_pps(const PpsFields& f, const SPS& sps) {
    auto bytes = build_pps_rbsp(f);
    BitstreamReader bs(bytes.data(), bytes.size());
    PPS pps;
    return pps.parse(bs, sps);
}

// 256x128 with 64x64 CTBs: 4x2 CTBs, MinCb 8 (log2_diff_cb = 3)
static SPS tiles_sps() {
    SpsFields f;
    f.width = 256;
    f.height = 128;
    return make_sps(f);
}

TEST(PPSValidation, AcceptsValuesAtTheLimits) {
    SPS sps = tiles_sps();
    PpsFields f;
    f.init_qp_minus26 = -26;  // QpBdOffsetY = 0 at 8 bits
    f.cu_qp_delta = true;
    f.diff_cu_qp_delta_depth = 3;
    f.cb_qp_offset = -12;
    f.cr_qp_offset = 12;
    f.tiles = true;
    f.tile_cols_minus1 = 3;
    f.tile_rows_minus1 = 1;
    f.uniform = false;
    f.col_width_minus1 = {0, 0, 0};  // three 1-CTB columns, the last gets 1
    f.row_height_minus1 = {0};
    f.deblock_control = true;
    f.beta_offset_div2 = 6;
    f.tc_offset_div2 = -6;
    f.log2_parallel_merge_level_minus2 = 4;  // CtbLog2SizeY - 2
    EXPECT_TRUE(parse_pps(f, sps));
    f.init_qp_minus26 = 25;
    EXPECT_TRUE(parse_pps(f, sps));
}

TEST(PPSValidation, RejectsInitQpOutOfRange) {
    SPS sps = tiles_sps();
    for (int32_t qp : {-27, 26, -1000}) {
        PpsFields f;
        f.init_qp_minus26 = qp;
        EXPECT_FALSE(parse_pps(f, sps)) << "init_qp_minus26=" << qp;
    }
}

TEST(PPSValidation, RejectsCuQpDeltaDepthBeyondCtb) {
    PpsFields f;
    f.cu_qp_delta = true;
    f.diff_cu_qp_delta_depth = 4;  // log2_diff_max_min_luma_coding_block_size = 3
    EXPECT_FALSE(parse_pps(f, tiles_sps()));
}

TEST(PPSValidation, RejectsChromaQpOffsetOutOfRange) {
    PpsFields f;
    f.cb_qp_offset = 13;
    EXPECT_FALSE(parse_pps(f, tiles_sps()));
    f.cb_qp_offset = 0;
    f.cr_qp_offset = -13;
    EXPECT_FALSE(parse_pps(f, tiles_sps()));
}

TEST(PPSValidation, RejectsMoreTilesThanCtbs) {
    SPS sps = tiles_sps();
    PpsFields f;
    f.tiles = true;
    f.tile_cols_minus1 = 4;  // 5 columns for 4 CTBs
    EXPECT_FALSE(parse_pps(f, sps));
    f.tile_cols_minus1 = 0;
    f.tile_rows_minus1 = 2;  // 3 rows for 2 CTBs
    EXPECT_FALSE(parse_pps(f, sps));
}

// The last column takes PicWidthInCtbsY minus the others: explicit widths that
// cover the picture leave it zero or negative, and the tile scan then writes
// past CtbAddrRsToTs.
TEST(PPSValidation, RejectsExplicitTileSizesCoveringThePicture) {
    SPS sps = tiles_sps();
    PpsFields f;
    f.tiles = true;
    f.uniform = false;
    f.tile_cols_minus1 = 1;
    f.col_width_minus1 = {3};  // first column 4 CTBs wide, nothing left
    EXPECT_FALSE(parse_pps(f, sps));
    f.col_width_minus1 = {0xFFFFFFF0u};
    EXPECT_FALSE(parse_pps(f, sps));
    f.tile_cols_minus1 = 0;
    f.col_width_minus1 = {};
    f.tile_rows_minus1 = 1;
    f.row_height_minus1 = {1};  // first row 2 CTBs high, nothing left
    EXPECT_FALSE(parse_pps(f, sps));
}

TEST(PPSValidation, RejectsDeblockingOffsetsOutOfRange) {
    PpsFields f;
    f.deblock_control = true;
    f.beta_offset_div2 = 7;
    EXPECT_FALSE(parse_pps(f, tiles_sps()));
    f.beta_offset_div2 = 0;
    f.tc_offset_div2 = -7;
    EXPECT_FALSE(parse_pps(f, tiles_sps()));
}

TEST(PPSValidation, RejectsParallelMergeLevelBeyondCtb) {
    PpsFields f;
    f.log2_parallel_merge_level_minus2 = 5;  // CtbLog2SizeY = 6
    EXPECT_FALSE(parse_pps(f, tiles_sps()));
}

// Slice headers: an IDR I slice of a 64x64 picture, then a P slice with one
// short-term RPS in the SPS.
static void put_idr_prefix(BitWriter& w, uint32_t slice_type = 2) {
    w.put_bit(1);         // first_slice_segment_in_pic_flag
    w.put_bit(0);         // no_output_of_prior_pics_flag
    w.put_ue(0);          // slice_pic_parameter_set_id
    w.put_ue(slice_type);
}

static void put_p_prefix(BitWriter& w) {
    w.put_bit(1);         // first_slice_segment_in_pic_flag
    w.put_ue(0);          // slice_pic_parameter_set_id
    w.put_ue(1);          // slice_type = P
    w.put_bits(0, 8);     // slice_pic_order_cnt_lsb
    w.put_bit(1);         // short_term_ref_pic_set_sps_flag → the single set
}

static bool parse_slice(BitWriter& w, const SPS& sps, const PPS& pps, NalUnitType type) {
    auto bytes = w.finish();
    BitstreamReader bs(bytes.data(), bytes.size());
    SliceHeader sh;
    return sh.parse(bs, sps, pps, type, 0);
}

static SPS p_sps() {
    SpsFields f;
    f.num_st_rps = 1;
    return make_sps(f);
}

TEST(SliceHeaderValidation, AcceptsIdrSliceAtTheLimits) {
    SPS sps = make_sps(SpsFields{});
    PPS pps{};
    pps.pps_slice_chroma_qp_offsets_present_flag = true;
    pps.deblocking_filter_override_enabled_flag = true;
    BitWriter w;
    put_idr_prefix(w);
    w.put_se(25);                   // slice_qp_delta → SliceQpY = 51
    w.put_se(12); w.put_se(-12);    // slice cb/cr qp offsets
    w.put_bit(1); w.put_bit(0);     // deblocking override, not disabled
    w.put_se(-6); w.put_se(6);      // beta, tc
    EXPECT_TRUE(parse_slice(w, sps, pps, NalUnitType::IDR_W_RADL));
}

TEST(SliceHeaderValidation, RejectsSliceTypeOutOfRange) {
    SPS sps = make_sps(SpsFields{});
    PPS pps{};
    BitWriter w;
    put_idr_prefix(w, 3);
    w.put_se(0);
    EXPECT_FALSE(parse_slice(w, sps, pps, NalUnitType::IDR_W_RADL));
}

TEST(SliceHeaderValidation, RejectsSliceQpOutOfRange) {
    SPS sps = make_sps(SpsFields{});
    PPS pps{};
    for (int32_t delta : {26, -27, -1000000}) {
        BitWriter w;
        put_idr_prefix(w);
        w.put_se(delta);
        EXPECT_FALSE(parse_slice(w, sps, pps, NalUnitType::IDR_W_RADL)) << "delta=" << delta;
    }
}

TEST(SliceHeaderValidation, RejectsChromaQpOffsetOutOfRange) {
    SPS sps = make_sps(SpsFields{});
    PPS pps{};
    pps.pps_slice_chroma_qp_offsets_present_flag = true;
    {
        BitWriter w;
        put_idr_prefix(w);
        w.put_se(0);
        w.put_se(13); w.put_se(0);
        EXPECT_FALSE(parse_slice(w, sps, pps, NalUnitType::IDR_W_RADL));
    }
    {
        // Each in range, but the sum with the PPS offset is not
        pps.pps_cr_qp_offset = 10;
        BitWriter w;
        put_idr_prefix(w);
        w.put_se(0);
        w.put_se(0); w.put_se(5);
        EXPECT_FALSE(parse_slice(w, sps, pps, NalUnitType::IDR_W_RADL));
    }
}

TEST(SliceHeaderValidation, RejectsDeblockingOffsetsOutOfRange) {
    SPS sps = make_sps(SpsFields{});
    PPS pps{};
    pps.deblocking_filter_override_enabled_flag = true;
    BitWriter w;
    put_idr_prefix(w);
    w.put_se(0);
    w.put_bit(1); w.put_bit(0);
    w.put_se(7); w.put_se(0);
    EXPECT_FALSE(parse_slice(w, sps, pps, NalUnitType::IDR_W_RADL));
}

TEST(SliceHeaderValidation, RejectsEntryPointOffsetLengthBeyond32Bits) {
    SpsFields f;
    f.width = 128;  // 2x1 CTBs, so one entry point is allowed
    SPS sps = make_sps(f);
    PPS pps{};
    pps.entropy_coding_sync_enabled_flag = true;
    BitWriter w;
    put_idr_prefix(w);
    w.put_se(0);
    w.put_ue(1);    // num_entry_point_offsets
    w.put_ue(32);   // offset_len_minus1 — 0..31
    EXPECT_FALSE(parse_slice(w, sps, pps, NalUnitType::IDR_W_RADL));
}

TEST(SliceHeaderValidation, RejectsOversizedHeaderExtension) {
    SPS sps = make_sps(SpsFields{});
    PPS pps{};
    pps.slice_segment_header_extension_present_flag = true;
    BitWriter w;
    put_idr_prefix(w);
    w.put_se(0);
    w.put_ue(257);  // slice_segment_header_extension_length — 0..256
    EXPECT_FALSE(parse_slice(w, sps, pps, NalUnitType::IDR_W_RADL));
}

// five_minus_max_num_merge_cand sizes the merge candidate list: 5 - x, with x
// read as a ue(v), went negative or wrapped and the list writes ran off the stack.
TEST(SliceHeaderValidation, RejectsMergeCandidateCountOutOfRange) {
    SPS sps = p_sps();
    PPS pps{};
    for (uint32_t v : {4u, 5u, 6u, 0xFFFFFFFDu}) {
        BitWriter w;
        put_p_prefix(w);
        w.put_bit(0);   // num_ref_idx_active_override_flag
        w.put_ue(v);    // five_minus_max_num_merge_cand
        w.put_se(0);    // slice_qp_delta
        EXPECT_EQ(parse_slice(w, sps, pps, NalUnitType::TRAIL_R), v == 4u) << "value=" << v;
    }
}

TEST(SliceHeaderValidation, RejectsCollocatedRefIdxBeyondItsList) {
    SPS sps = p_sps();
    sps.sps_temporal_mvp_enabled_flag = true;
    PPS pps{};
    for (uint32_t idx : {1u, 2u}) {
        BitWriter w;
        put_p_prefix(w);
        w.put_bit(1);   // slice_temporal_mvp_enabled_flag
        w.put_bit(1);   // num_ref_idx_active_override_flag
        w.put_ue(1);    // num_ref_idx_l0_active_minus1 → 2 entries
        w.put_ue(idx);  // collocated_ref_idx (P: from L0)
        w.put_ue(0);    // five_minus_max_num_merge_cand
        w.put_se(0);
        EXPECT_EQ(parse_slice(w, sps, pps, NalUnitType::TRAIL_R), idx == 1u) << "idx=" << idx;
    }
}

// P slice with weighted prediction, one reference, luma and chroma weights
static bool parse_weighted_p(uint32_t luma_denom, int32_t chroma_delta_denom,
                             int32_t luma_delta, int32_t luma_offset,
                             int32_t chroma_delta, int32_t chroma_offset) {
    SPS sps = p_sps();
    PPS pps{};
    pps.weighted_pred_flag = true;
    BitWriter w;
    put_p_prefix(w);
    w.put_bit(0);                   // num_ref_idx_active_override_flag
    w.put_ue(luma_denom);
    w.put_se(chroma_delta_denom);
    w.put_bit(1);                   // luma_weight_l0_flag[0]
    w.put_bit(1);                   // chroma_weight_l0_flag[0]
    w.put_se(luma_delta); w.put_se(luma_offset);
    for (int j = 0; j < 2; j++) { w.put_se(chroma_delta); w.put_se(chroma_offset); }
    w.put_ue(0);                    // five_minus_max_num_merge_cand
    w.put_se(0);
    return parse_slice(w, sps, pps, NalUnitType::TRAIL_R);
}

TEST(SliceHeaderValidation, WeightTableRanges) {
    EXPECT_TRUE(parse_weighted_p(7, 0, 127, -128, -128, 511));
    EXPECT_TRUE(parse_weighted_p(0, 7, -128, 127, 127, -512));
    EXPECT_FALSE(parse_weighted_p(8, 0, 0, 0, 0, 0));    // luma denom
    EXPECT_FALSE(parse_weighted_p(7, 1, 0, 0, 0, 0));    // chroma denom 8
    EXPECT_FALSE(parse_weighted_p(0, -1, 0, 0, 0, 0));   // chroma denom -1
    EXPECT_FALSE(parse_weighted_p(0, 0, 128, 0, 0, 0));  // luma weight delta
    EXPECT_FALSE(parse_weighted_p(0, 0, 0, -129, 0, 0)); // luma offset
    EXPECT_FALSE(parse_weighted_p(0, 0, 0, 0, 128, 0));  // chroma weight delta
    EXPECT_FALSE(parse_weighted_p(0, 0, 0, 0, 0, 512));  // chroma offset delta
    EXPECT_FALSE(parse_weighted_p(0, 0, 65536, 0, 0, 0)); // wrapped by int16 narrowing
}

// The DPB bumps on these values: out of range, decoded pictures piled up
// without limit before any was output.
TEST(SPSValidation, RejectsDpbBufferingOutOfRange) {
    SPS sps;
    SpsFields f;
    f.max_dec_pic_buffering_minus1 = 15;  // MaxDpbSize - 1
    f.max_num_reorder_pics = 15;
    EXPECT_TRUE(parse_sps_bytes(build_sps_rbsp(f), sps));
    f.max_dec_pic_buffering_minus1 = 16;
    EXPECT_FALSE(parse_sps_bytes(build_sps_rbsp(f), sps));
    f.max_dec_pic_buffering_minus1 = 4;
    f.max_num_reorder_pics = 5;           // more reordering than buffering
    EXPECT_FALSE(parse_sps_bytes(build_sps_rbsp(f), sps));
}

// A PPS is re-parsed against its SPS when that SPS is replaced. The range
// checks above depend on the SPS, so the re-parse can now fail: the PPS
// parsed against the old SPS, with tile scan tables sized for the old
// picture, must not stay active.
static NalUnit make_nal(NalUnitType type, std::vector<uint8_t> rbsp) {
    NalUnit nal{};
    nal.header.nal_unit_type = type;
    nal.header.nuh_layer_id = 0;
    nal.header.nuh_temporal_id_plus1 = 1;
    nal.rbsp = std::move(rbsp);
    return nal;
}

static bool slice_after_sps_change(uint32_t log2_parallel_merge_level_minus2) {
    ParameterSetManager mgr;
    SpsFields big_ctb;                       // CtbLog2SizeY = 6
    EXPECT_TRUE(mgr.process_nal(make_nal(NalUnitType::SPS_NUT, build_sps_rbsp(big_ctb))));
    PpsFields p;
    p.log2_parallel_merge_level_minus2 = log2_parallel_merge_level_minus2;
    EXPECT_TRUE(mgr.process_nal(make_nal(NalUnitType::PPS_NUT, build_pps_rbsp(p))));

    SpsFields small_ctb;
    small_ctb.log2_diff_cb = 2;              // CtbLog2SizeY = 5: merge level up to 3
    EXPECT_TRUE(mgr.process_nal(make_nal(NalUnitType::SPS_NUT, build_sps_rbsp(small_ctb))));

    BitWriter w;
    put_idr_prefix(w);
    w.put_se(0);                             // slice_qp_delta
    w.put_bit(1);                            // slice_loop_filter_across_slices_enabled_flag
    SliceHeader sh;
    return mgr.parse_slice_header(sh, make_nal(NalUnitType::IDR_W_RADL, w.finish()));
}

TEST(ParameterSetActivation, KeepsAPpsStillValidAgainstTheNewSps) {
    EXPECT_TRUE(slice_after_sps_change(3));
}

TEST(ParameterSetActivation, DropsAPpsThatFailsAgainstTheNewSps) {
    EXPECT_FALSE(slice_after_sps_change(4));
}
