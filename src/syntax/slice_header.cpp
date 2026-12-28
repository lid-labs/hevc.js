#include "syntax/slice_header.h"
#include "syntax/pps.h"
#include "bitstream/bitstream_reader.h"
#include "common/types.h"
#include "common/debug.h"

namespace hevc {

// Spec §7.3.6.3 — pred_weight_table()
static bool parse_pred_weight_table(BitstreamReader& bs, PredWeightTable& pwt,
                                     const SPS& sps, SliceType slice_type,
                                     uint32_t num_ref_idx_l0, uint32_t num_ref_idx_l1) {
    pwt.luma_log2_weight_denom = bs.read_ue();

    if (sps.ChromaArrayType != 0) {
        pwt.delta_chroma_log2_weight_denom = bs.read_se();
    }

    // §7.4.7.3: both denominators in 0..7 — they are shifts below
    const int64_t chromaDenom = static_cast<int64_t>(pwt.luma_log2_weight_denom) +
                                pwt.delta_chroma_log2_weight_denom;
    if (pwt.luma_log2_weight_denom > 7 || chromaDenom < 0 || chromaDenom > 7) {
        HEVC_LOG(PARSE, "Slice rejected: weight denoms luma=%u chroma=%lld",
                 pwt.luma_log2_weight_denom, static_cast<long long>(chromaDenom));
        return false;
    }

    // §7.4.7.3, high_precision_offsets_enabled_flag = 0: weight deltas and
    // luma offsets in -128..127, chroma offset deltas in -512..511. Checked
    // before the int16 narrowing below, which would otherwise wrap them.
    auto in_range = [](int32_t v, int32_t lo, int32_t hi) { return v >= lo && v <= hi; };
    bool ok = true;
    auto read_bounded = [&](int32_t lo, int32_t hi) -> int16_t {
        int32_t v = bs.read_se();
        if (!in_range(v, lo, hi)) ok = false;
        return static_cast<int16_t>(v);
    };

    // L0 luma weight flags
    for (uint32_t i = 0; i <= num_ref_idx_l0; i++) {
        pwt.l0[i].luma_weight_flag = bs.read_flag();
    }

    // L0 chroma weight flags
    if (sps.ChromaArrayType != 0) {
        for (uint32_t i = 0; i <= num_ref_idx_l0; i++) {
            pwt.l0[i].chroma_weight_flag = bs.read_flag();
        }
    }

    // Derived chroma log2 weight denom (spec §7.4.7.3)
    int chromaLog2WeightDenom = static_cast<int>(pwt.luma_log2_weight_denom) +
                                pwt.delta_chroma_log2_weight_denom;

    // L0 weight/offset values — derive final values per spec §7.4.7.3
    for (uint32_t i = 0; i <= num_ref_idx_l0; i++) {
        if (pwt.l0[i].luma_weight_flag) {
            int16_t delta = read_bounded(-128, 127);
            pwt.l0[i].luma_weight = static_cast<int16_t>((1 << pwt.luma_log2_weight_denom) + delta);
            pwt.l0[i].luma_offset = read_bounded(-128, 127);
        } else {
            pwt.l0[i].luma_weight = static_cast<int16_t>(1 << pwt.luma_log2_weight_denom);
            pwt.l0[i].luma_offset = 0;
        }
        if (pwt.l0[i].chroma_weight_flag) {
            for (int j = 0; j < 2; j++) {
                int16_t delta_weight = read_bounded(-128, 127);
                int16_t delta_offset = read_bounded(-512, 511);
                pwt.l0[i].chroma_weight[j] = static_cast<int16_t>((1 << chromaLog2WeightDenom) + delta_weight);
                pwt.l0[i].chroma_offset[j] = static_cast<int16_t>(
                    Clip3(-128, 127,
                          static_cast<int>(delta_offset) -
                          ((128 * pwt.l0[i].chroma_weight[j]) >> chromaLog2WeightDenom) + 128));
            }
        } else {
            for (int j = 0; j < 2; j++) {
                pwt.l0[i].chroma_weight[j] = static_cast<int16_t>(1 << chromaLog2WeightDenom);
                pwt.l0[i].chroma_offset[j] = 0;
            }
        }
    }

    // L1 (B-slices only)
    if (slice_type == SliceType::B) {
        // L1 luma weight flags
        for (uint32_t i = 0; i <= num_ref_idx_l1; i++) {
            pwt.l1[i].luma_weight_flag = bs.read_flag();
        }
        if (sps.ChromaArrayType != 0) {
            for (uint32_t i = 0; i <= num_ref_idx_l1; i++) {
                pwt.l1[i].chroma_weight_flag = bs.read_flag();
            }
        }
        for (uint32_t i = 0; i <= num_ref_idx_l1; i++) {
            if (pwt.l1[i].luma_weight_flag) {
                int16_t delta = read_bounded(-128, 127);
                pwt.l1[i].luma_weight = static_cast<int16_t>((1 << pwt.luma_log2_weight_denom) + delta);
                pwt.l1[i].luma_offset = read_bounded(-128, 127);
            } else {
                pwt.l1[i].luma_weight = static_cast<int16_t>(1 << pwt.luma_log2_weight_denom);
                pwt.l1[i].luma_offset = 0;
            }
            if (pwt.l1[i].chroma_weight_flag) {
                for (int j = 0; j < 2; j++) {
                    int16_t delta_weight = read_bounded(-128, 127);
                    int16_t delta_offset = read_bounded(-512, 511);
                    pwt.l1[i].chroma_weight[j] = static_cast<int16_t>((1 << chromaLog2WeightDenom) + delta_weight);
                    pwt.l1[i].chroma_offset[j] = static_cast<int16_t>(
                        Clip3(-128, 127,
                              static_cast<int>(delta_offset) -
                              ((128 * pwt.l1[i].chroma_weight[j]) >> chromaLog2WeightDenom) + 128));
                }
            } else {
                for (int j = 0; j < 2; j++) {
                    pwt.l1[i].chroma_weight[j] = static_cast<int16_t>(1 << chromaLog2WeightDenom);
                    pwt.l1[i].chroma_offset[j] = 0;
                }
            }
        }
    }

    if (!ok) {
        HEVC_LOG(PARSE, "Slice rejected: prediction weight or offset out of range%s", "");
        return false;
    }
    return true;
}

// Calculate ceil(log2(x)) for the number of bits needed to represent values 0..x-1
static int ceil_log2(int x) {
    if (x <= 1) return 0;
    int bits = 0;
    x--;
    while (x > 0) {
        bits++;
        x >>= 1;
    }
    return bits;
}

// Spec §7.3.6.1 — slice_segment_header()
bool SliceHeader::parse(BitstreamReader& bs, const SPS& sps, const PPS& pps,
                         NalUnitType nal_type, uint8_t nuh_temporal_id) {
    first_slice_segment_in_pic_flag = bs.read_flag();

    // no_output_of_prior_pics_flag — present only in IRAP pictures
    if (is_irap(nal_type)) {
        no_output_of_prior_pics_flag = bs.read_flag();
    }

    slice_pic_parameter_set_id = bs.read_ue();

    // Dependent slice segment
    dependent_slice_segment_flag = false;
    if (!first_slice_segment_in_pic_flag) {
        if (pps.dependent_slice_segments_enabled_flag) {
            dependent_slice_segment_flag = bs.read_flag();
        }
        // slice_segment_address — u(v) where v = Ceil(Log2(PicSizeInCtbsY))
        int addr_bits = ceil_log2(sps.PicSizeInCtbsY);
        slice_segment_address = bs.read_bits(addr_bits);
        // §7.4.7.1: address < PicSizeInCtbsY (read_bits can exceed it for
        // non-power-of-2 CTB counts); indexes CtbAddrRsToTs downstream
        if (slice_segment_address >= static_cast<uint32_t>(sps.PicSizeInCtbsY)) {
            HEVC_LOG(PARSE, "Slice rejected: segment_address=%u PicSizeInCtbsY=%d",
                     slice_segment_address, sps.PicSizeInCtbsY);
            return false;
        }
    }

    // §7.3.6.1: entry points, header extension and alignment end every slice
    // segment header, dependent ones included
    auto parse_segment_tail = [&]() -> bool {
        // Entry point offsets
        if (pps.tiles_enabled_flag || pps.entropy_coding_sync_enabled_flag) {
            num_entry_point_offsets = bs.read_ue();
            // §7.4.7.1: bounded by the CTB count — caps the resize below
            if (num_entry_point_offsets >= static_cast<uint32_t>(sps.PicSizeInCtbsY)) {
                HEVC_LOG(PARSE, "Slice rejected: num_entry_point_offsets=%u",
                         num_entry_point_offsets);
                return false;
            }
            if (num_entry_point_offsets > 0) {
                uint32_t offset_len_minus1 = bs.read_ue();
                // §7.4.7.1: 0..31 — read_bits takes at most 32
                if (offset_len_minus1 > 31) {
                    HEVC_LOG(PARSE, "Slice rejected: offset_len_minus1=%u", offset_len_minus1);
                    return false;
                }
                entry_point_offset_minus1.resize(num_entry_point_offsets);
                for (uint32_t i = 0; i < num_entry_point_offsets; i++) {
                    entry_point_offset_minus1[i] = bs.read_bits(static_cast<int>(offset_len_minus1) + 1);
                }
            }
        }

        // Slice segment header extension
        if (pps.slice_segment_header_extension_present_flag) {
            uint32_t ext_length = bs.read_ue();
            // §7.4.7.1: 0..256
            if (ext_length > 256) {
                HEVC_LOG(PARSE, "Slice rejected: header extension length=%u", ext_length);
                return false;
            }
            for (uint32_t i = 0; i < ext_length; i++) {
                bs.read_bits(8);  // slice_segment_header_extension_data_byte
            }
        }

        // byte_alignment()
        bs.byte_alignment();
        return true;
    };

    // The fields up to the entry points are only present for independent
    // slice segments: dependent ones inherit them from theirs
    if (dependent_slice_segment_flag) {
        return parse_segment_tail();
    }
    SliceAddrRs = slice_segment_address;

    // Extra slice header bits (reserved)
    for (int i = 0; i < pps.num_extra_slice_header_bits; i++) {
        bs.read_flag();  // slice_reserved_flag[i]
    }

    const uint32_t slice_type_value = bs.read_ue();
    // §7.4.7.1: 0 (B), 1 (P) or 2 (I)
    if (slice_type_value > 2) {
        HEVC_LOG(PARSE, "Slice rejected: slice_type=%u", slice_type_value);
        return false;
    }
    slice_type = static_cast<SliceType>(slice_type_value);

    if (pps.output_flag_present_flag) {
        pic_output_flag = bs.read_flag();
    }

    if (sps.separate_colour_plane_flag) {
        colour_plane_id = bs.read_bits(2);
    }

    // POC and reference picture sets — not present for IDR
    if (!is_idr(nal_type)) {
        // slice_pic_order_cnt_lsb — u(v), v = log2_max_pic_order_cnt_lsb_minus4 + 4
        int poc_bits = static_cast<int>(sps.log2_max_pic_order_cnt_lsb_minus4) + 4;
        slice_pic_order_cnt_lsb = bs.read_bits(poc_bits);

        // Short-term reference picture set
        short_term_ref_pic_set_sps_flag = bs.read_flag();
        if (!short_term_ref_pic_set_sps_flag) {
            // Parse inline short-term RPS
            if (!st_rps.parse(bs, static_cast<int>(sps.num_short_term_ref_pic_sets),
                              static_cast<int>(sps.num_short_term_ref_pic_sets),
                              sps.st_ref_pic_sets)) return false;
            active_rps = &st_rps;
        } else {
            short_term_ref_pic_set_idx = 0;
            if (sps.num_short_term_ref_pic_sets > 1) {
                int idx_bits = ceil_log2(static_cast<int>(sps.num_short_term_ref_pic_sets));
                short_term_ref_pic_set_idx = bs.read_bits(idx_bits);
            }
            // §7.4.7.1: idx < num sets (read_bits can exceed it for non-power-of-2 counts)
            if (short_term_ref_pic_set_idx >= sps.num_short_term_ref_pic_sets) {
                HEVC_LOG(PARSE, "Slice rejected: st_rps_idx=%u num_sets=%u",
                         short_term_ref_pic_set_idx, sps.num_short_term_ref_pic_sets);
                return false;
            }
            active_rps = &sps.st_ref_pic_sets[short_term_ref_pic_set_idx];
        }

        // Long-term reference pictures
        if (sps.long_term_ref_pics_present_flag) {
            num_long_term_sps = 0;
            if (sps.num_long_term_ref_pics_sps > 0) {
                num_long_term_sps = bs.read_ue();
            }
            num_long_term_pics = bs.read_ue();
            // §7.4.7.1: sps subset bounded by the SPS count; arrays hold 32 entries
            if (num_long_term_sps > sps.num_long_term_ref_pics_sps ||
                num_long_term_pics > 32 ||
                num_long_term_sps + num_long_term_pics > 32) {
                HEVC_LOG(PARSE, "Slice rejected: num_long_term sps=%u pics=%u",
                         num_long_term_sps, num_long_term_pics);
                return false;
            }

            int poc_lsb_bits = static_cast<int>(sps.log2_max_pic_order_cnt_lsb_minus4) + 4;
            int lt_sps_bits = (sps.num_long_term_ref_pics_sps > 1)
                              ? ceil_log2(static_cast<int>(sps.num_long_term_ref_pics_sps))
                              : 0;

            for (uint32_t i = 0; i < num_long_term_sps + num_long_term_pics; i++) {
                if (i < num_long_term_sps) {
                    lt_idx_sps[i] = 0;  // §7.4.7.1 infers 0 when it is not coded
                    if (sps.num_long_term_ref_pics_sps > 1) {
                        lt_idx_sps[i] = bs.read_bits(lt_sps_bits);
                        // §7.4.7.1: lt_idx_sps indexes the SPS long-term tables
                        if (lt_idx_sps[i] >= sps.num_long_term_ref_pics_sps) {
                            HEVC_LOG(PARSE, "Slice rejected: lt_idx_sps=%u", lt_idx_sps[i]);
                            return false;
                        }
                    }
                    // §7.4.7.1: PocLsbLt and UsedByCurrPicLt are derived from the SPS
                    // tables here, not coded in the slice — the DPB reads them alike.
                    poc_lsb_lt[i] = sps.lt_ref_pic_poc_lsb_sps[lt_idx_sps[i]];
                    used_by_curr_pic_lt_flag[i] = sps.used_by_curr_pic_lt_sps_flag[lt_idx_sps[i]];
                } else {
                    poc_lsb_lt[i] = bs.read_bits(poc_lsb_bits);
                    used_by_curr_pic_lt_flag[i] = bs.read_flag();
                }
                delta_poc_msb_present_flag[i] = bs.read_flag();
                if (delta_poc_msb_present_flag[i]) {
                    delta_poc_msb_cycle_lt[i] = bs.read_ue();
                } else {
                    // §7.4.7.1 infers 0. Written rather than assumed: parse() does
                    // not reset the header it is handed.
                    delta_poc_msb_cycle_lt[i] = 0;
                }
                // §7.4.7.1: the value accumulates, restarting at the first entry
                // of each run — the SPS-sourced one and the slice-coded one.
                DeltaPocMsbCycleLt[i] = (i == 0 || i == num_long_term_sps)
                    ? delta_poc_msb_cycle_lt[i]
                    : delta_poc_msb_cycle_lt[i] + DeltaPocMsbCycleLt[i - 1];
            }
        }

        // Temporal MVP
        if (sps.sps_temporal_mvp_enabled_flag) {
            slice_temporal_mvp_enabled_flag = bs.read_flag();
        }
    } else {
        // IDR: POC = 0, no RPS
        slice_pic_order_cnt_lsb = 0;
    }

    // SAO
    if (sps.sample_adaptive_offset_enabled_flag) {
        slice_sao_luma_flag = bs.read_flag();
        if (sps.ChromaArrayType != 0) {
            slice_sao_chroma_flag = bs.read_flag();
        }
    }

    // P/B slice specific fields
    if (slice_type == SliceType::P || slice_type == SliceType::B) {
        num_ref_idx_active_override_flag = bs.read_flag();
        if (num_ref_idx_active_override_flag) {
            num_ref_idx_l0_active_minus1 = bs.read_ue();
            if (slice_type == SliceType::B) {
                num_ref_idx_l1_active_minus1 = bs.read_ue();
            }
        } else {
            num_ref_idx_l0_active_minus1 = pps.num_ref_idx_l0_default_active_minus1;
            num_ref_idx_l1_active_minus1 = pps.num_ref_idx_l1_default_active_minus1;
        }
        // §7.4.7.1: range 0..14 — the ref list and weight arrays hold 16 entries
        if (num_ref_idx_l0_active_minus1 > 14 || num_ref_idx_l1_active_minus1 > 14) {
            HEVC_LOG(PARSE, "Slice rejected: num_ref_idx l0=%u l1=%u",
                     num_ref_idx_l0_active_minus1, num_ref_idx_l1_active_minus1);
            return false;
        }

        // NumPicTotalCurr — derived from active RPS
        // For ref_pic_lists_modification: need NumPicTotalCurr > 1
        int NumPicTotalCurr = 0;
        if (active_rps) {
            for (uint32_t i = 0; i < active_rps->NumNegativePics; i++) {
                if (active_rps->UsedByCurrPicS0[i]) NumPicTotalCurr++;
            }
            for (uint32_t i = 0; i < active_rps->NumPositivePics; i++) {
                if (active_rps->UsedByCurrPicS1[i]) NumPicTotalCurr++;
            }
        }
        for (uint32_t i = 0; i < num_long_term_sps + num_long_term_pics; i++) {
            bool used = false;
            if (i < num_long_term_sps) {
                used = sps.used_by_curr_pic_lt_sps_flag[lt_idx_sps[i]];
            } else {
                used = used_by_curr_pic_lt_flag[i];
            }
            if (used) NumPicTotalCurr++;
        }

        // §7.4.7.1: with no picture marked as used by the current picture, §8.3.4's
        // RefPicListTemp loops have nothing to advance on and never terminate.
        if (NumPicTotalCurr == 0) {
            HEVC_LOG(PARSE, "Slice rejected: NumPicTotalCurr == 0 on slice_type=%d",
                     static_cast<int>(slice_type));
            return false;
        }

        // ref_pic_lists_modification()
        if (pps.lists_modification_present_flag && NumPicTotalCurr > 1) {
            int listEntryBits = ceil_log2(NumPicTotalCurr);

            ref_pic_list_modification_flag_l0 = bs.read_flag();
            if (ref_pic_list_modification_flag_l0) {
                for (uint32_t i = 0; i <= num_ref_idx_l0_active_minus1; i++) {
                    list_entry_l0[i] = bs.read_bits(listEntryBits);
                    // §7.4.7.2: range 0..NumPicTotalCurr-1 — listEntryBits holds larger
                    // values whenever NumPicTotalCurr is not a power of two.
                    if (list_entry_l0[i] >= static_cast<uint32_t>(NumPicTotalCurr)) {
                        HEVC_LOG(PARSE, "Slice rejected: list_entry_l0[%u]=%u >= NumPicTotalCurr=%d",
                                 i, list_entry_l0[i], NumPicTotalCurr);
                        return false;
                    }
                }
            }

            if (slice_type == SliceType::B) {
                ref_pic_list_modification_flag_l1 = bs.read_flag();
                if (ref_pic_list_modification_flag_l1) {
                    for (uint32_t i = 0; i <= num_ref_idx_l1_active_minus1; i++) {
                        list_entry_l1[i] = bs.read_bits(listEntryBits);
                        if (list_entry_l1[i] >= static_cast<uint32_t>(NumPicTotalCurr)) {
                            HEVC_LOG(PARSE, "Slice rejected: list_entry_l1[%u]=%u >= NumPicTotalCurr=%d",
                                     i, list_entry_l1[i], NumPicTotalCurr);
                            return false;
                        }
                    }
                }
            }
        }

        if (slice_type == SliceType::B) {
            mvd_l1_zero_flag = bs.read_flag();
        }

        if (pps.cabac_init_present_flag) {
            cabac_init_flag = bs.read_flag();
        }

        if (slice_temporal_mvp_enabled_flag) {
            if (slice_type == SliceType::B) {
                collocated_from_l0_flag = bs.read_flag();
            }
            if ((collocated_from_l0_flag && num_ref_idx_l0_active_minus1 > 0) ||
                (!collocated_from_l0_flag && num_ref_idx_l1_active_minus1 > 0)) {
                collocated_ref_idx = bs.read_ue();
                // §7.4.7.1: indexes the list it is taken from
                const uint32_t maxIdx = collocated_from_l0_flag ? num_ref_idx_l0_active_minus1
                                                                : num_ref_idx_l1_active_minus1;
                if (collocated_ref_idx > maxIdx) {
                    HEVC_LOG(PARSE, "Slice rejected: collocated_ref_idx=%u > %u",
                             collocated_ref_idx, maxIdx);
                    return false;
                }
            }
        }

        // Prediction weight table
        if ((pps.weighted_pred_flag && slice_type == SliceType::P) ||
            (pps.weighted_bipred_flag && slice_type == SliceType::B)) {
            if (!parse_pred_weight_table(bs, pred_weight_table, sps, slice_type,
                                         num_ref_idx_l0_active_minus1,
                                         num_ref_idx_l1_active_minus1)) return false;
        }

        five_minus_max_num_merge_cand = bs.read_ue();
        // §7.4.7.1: MaxNumMergeCand in 1..5 — it sizes the merge candidate list
        if (five_minus_max_num_merge_cand > 4) {
            HEVC_LOG(PARSE, "Slice rejected: five_minus_max_num_merge_cand=%u",
                     five_minus_max_num_merge_cand);
            return false;
        }
        MaxNumMergeCand = 5 - static_cast<int>(five_minus_max_num_merge_cand);

        // motion_vector_resolution_control_idc == 2: use_integer_mv_flag
        // Not applicable for Main profile, skip
    }

    // QP
    slice_qp_delta = bs.read_se();
    // §7.4.7.1: SliceQpY in -QpBdOffsetY..51. 64-bit sum: slice_qp_delta is
    // an se(v) and could overflow the int addition.
    {
        const int64_t qp = 26 + static_cast<int64_t>(pps.init_qp_minus26) + slice_qp_delta;
        if (qp < -sps.QpBdOffsetY || qp > 51) {
            HEVC_LOG(PARSE, "Slice rejected: SliceQpY=%lld", static_cast<long long>(qp));
            return false;
        }
        SliceQpY = static_cast<int>(qp);
    }

    if (pps.pps_slice_chroma_qp_offsets_present_flag) {
        slice_cb_qp_offset = bs.read_se();
        slice_cr_qp_offset = bs.read_se();
        // §7.4.7.1: -12..12, and so is the sum with the PPS offset
        auto bad = [](int32_t slice, int32_t pic) {
            return slice < -12 || slice > 12 || slice + pic < -12 || slice + pic > 12;
        };
        if (bad(slice_cb_qp_offset, pps.pps_cb_qp_offset) ||
            bad(slice_cr_qp_offset, pps.pps_cr_qp_offset)) {
            HEVC_LOG(PARSE, "Slice rejected: chroma qp offsets cb=%d cr=%d",
                     slice_cb_qp_offset, slice_cr_qp_offset);
            return false;
        }
    }

    // cu_chroma_qp_offset_enabled_flag — only if chroma_qp_offset_list_enabled_flag
    // (PPS range extension, not Main profile) — skip

    // Deblocking
    slice_deblocking_filter_disabled_flag = pps.pps_deblocking_filter_disabled_flag;
    slice_beta_offset_div2 = pps.pps_beta_offset_div2;
    slice_tc_offset_div2 = pps.pps_tc_offset_div2;

    if (pps.deblocking_filter_override_enabled_flag) {
        deblocking_filter_override_flag = bs.read_flag();
    }
    if (deblocking_filter_override_flag) {
        slice_deblocking_filter_disabled_flag = bs.read_flag();
        if (!slice_deblocking_filter_disabled_flag) {
            slice_beta_offset_div2 = bs.read_se();
            slice_tc_offset_div2 = bs.read_se();
            // §7.4.7.1: -6..6
            if (slice_beta_offset_div2 < -6 || slice_beta_offset_div2 > 6 ||
                slice_tc_offset_div2 < -6 || slice_tc_offset_div2 > 6) {
                HEVC_LOG(PARSE, "Slice rejected: deblocking offsets beta=%d tc=%d",
                         slice_beta_offset_div2, slice_tc_offset_div2);
                return false;
            }
        }
    }

    // Loop filter across slices — infer from PPS when not present (spec §7.4.7.1)
    slice_loop_filter_across_slices_enabled_flag = pps.pps_loop_filter_across_slices_enabled_flag;
    if (pps.pps_loop_filter_across_slices_enabled_flag &&
        (slice_sao_luma_flag || slice_sao_chroma_flag ||
         !slice_deblocking_filter_disabled_flag)) {
        slice_loop_filter_across_slices_enabled_flag = bs.read_flag();
    }

    if (!parse_segment_tail()) return false;

    HEVC_LOG(PARSE, "Slice: type=%d poc_lsb=%d qp=%d addr=%d first=%d dep=%d",
             static_cast<int>(slice_type), slice_pic_order_cnt_lsb, SliceQpY,
             slice_segment_address, first_slice_segment_in_pic_flag ? 1 : 0,
             dependent_slice_segment_flag ? 1 : 0);

    (void)nuh_temporal_id;
    return true;
}

} // namespace hevc
