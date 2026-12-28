#include "decoding/dpb.h"
#include "syntax/pps.h"
#include "common/debug.h"

#include <algorithm>
#include <cstdio>

namespace hevc {

// ============================================================
// §8.3.1 — Decoding process for picture order count
// ============================================================

int32_t DPB::derive_poc(const SliceHeader& sh, const SPS& sps,
                         NalUnitType nal_type, uint8_t nuh_temporal_id) {
    int32_t MaxPicOrderCntLsb = 1 << (sps.log2_max_pic_order_cnt_lsb_minus4 + 4);
    int32_t PicOrderCntMsb;

    // §8.3.1: IRAP with NoRaslOutputFlag = 1 → reset
    bool isIRAP = is_irap(nal_type);
    // NoRaslOutputFlag: IDR, BLA, or the IRAP that opens decoding (§8.1)
    bool NoRaslOutputFlag = false;
    if (nal_type == NalUnitType::IDR_W_RADL || nal_type == NalUnitType::IDR_N_LP) {
        NoRaslOutputFlag = true;
    } else if (nal_type == NalUnitType::BLA_W_LP || nal_type == NalUnitType::BLA_W_RADL ||
               nal_type == NalUnitType::BLA_N_LP) {
        NoRaslOutputFlag = true;
    } else if (isIRAP && cvs_start_pending_) {
        // §8.1: the first IRAP to open decoding — nothing before it was decoded,
        // so its RASL pictures have no references.
        NoRaslOutputFlag = true;
    }

    // §C.5.2.2: an IRAP with NoRaslOutputFlag = 1 that is not picture 0 drops
    // the pictures pending output when NoOutputOfPriorPicsFlag is 1 — always for
    // a CRA, from the slice header otherwise. The CRA that opens the bitstream
    // is left alone, as ffmpeg does: it forces the flag on a CRA only after an
    // EOS (hevcdec.c, hls_slice_header).
    no_output_of_prior_pics_ = false;
    if (isIRAP && NoRaslOutputFlag) {
        no_output_of_prior_pics_ = nal_type == NalUnitType::CRA_NUT
                                       ? after_eos_
                                       : sh.no_output_of_prior_pics_flag;
    }

    // Consumed by the IRAP that opens the sequence, so the IRAPs that follow
    // inside it are judged on their own type.
    if (isIRAP) {
        cvs_start_pending_ = false;
        after_eos_ = false;
    }

    // Keep it for the RASL pictures that follow this IRAP: §8.1 clears their
    // PicOutputFlag when it is 1, and they are decoded after this call returns.
    if (isIRAP) no_rasl_output_flag_ = NoRaslOutputFlag;

    if (isIRAP && NoRaslOutputFlag) {
        // §8.3.1: "PicOrderCntMsb is set equal to 0"
        PicOrderCntMsb = 0;
    } else {
        // §8.3.1 eq 8-1: MSB derivation with wrap-around
        int32_t prevLsb = prev_poc_lsb_;
        int32_t prevMsb = prev_poc_msb_;
        int32_t curLsb = static_cast<int32_t>(sh.slice_pic_order_cnt_lsb);

        if (curLsb < prevLsb && (prevLsb - curLsb) >= MaxPicOrderCntLsb / 2)
            PicOrderCntMsb = prevMsb + MaxPicOrderCntLsb;
        else if (curLsb > prevLsb && (curLsb - prevLsb) > MaxPicOrderCntLsb / 2)
            PicOrderCntMsb = prevMsb - MaxPicOrderCntLsb;
        else
            PicOrderCntMsb = prevMsb;
    }

    // §8.3.1 eq 8-2
    int32_t PicOrderCntVal = PicOrderCntMsb + static_cast<int32_t>(sh.slice_pic_order_cnt_lsb);

    // §8.3.1: Update prevTid0Pic state
    // "Let prevTid0Pic be the previous picture in decoding order that has
    //  TemporalId equal to 0 and that is not a RASL, RADL or SLNR picture."
    bool isRASL = (nal_type == NalUnitType::RASL_R || nal_type == NalUnitType::RASL_N);
    bool isRADL = (nal_type == NalUnitType::RADL_R || nal_type == NalUnitType::RADL_N);
    // A sub-layer non-reference picture is one of the even VCL types up to 14
    // (TRAIL_N, TSA_N, STSA_N, RADL_N, RASL_N, RSV_VCL_N10/12/14), whatever its
    // TemporalId. An IRAP is its own prevTid0Pic, with its own lsb.
    const int typeVal = static_cast<int>(nal_type);
    bool isSLNR = typeVal <= 14 && (typeVal % 2) == 0;
    if (nuh_temporal_id == 0 && !isRASL && !isRADL && !isSLNR) {
        prev_poc_lsb_ = static_cast<int32_t>(sh.slice_pic_order_cnt_lsb);
        prev_poc_msb_ = PicOrderCntMsb;
    }

    HEVC_LOG(PARSE, "POC derived: %d (lsb=%d, msb=%d)",
             PicOrderCntVal, sh.slice_pic_order_cnt_lsb, PicOrderCntMsb);

    return PicOrderCntVal;
}

void DPB::end_of_sequence() {
    cvs_start_pending_ = true;
    after_eos_ = true;
}

std::vector<Picture*> DPB::discard_prior_output() {
    // The pictures the spec's bumping process output before this IRAP are not
    // dropped, whenever the caller drains them: only those still pending are.
    std::vector<Picture*> dropped;
    for (auto& pic : pictures_) {
        if (pic->needed_for_output && !pic->spec_output) {
            pic->needed_for_output = false;
            dropped.push_back(pic.get());
        }
    }
    std::sort(dropped.begin(), dropped.end(), [](const Picture* a, const Picture* b) {
        if (a->cvs_id != b->cvs_id) return a->cvs_id < b->cvs_id;
        return a->poc < b->poc;
    });
    return dropped;
}

void DPB::output_all_prior() {
    for (auto& pic : pictures_) {
        if (pic->needed_for_output) pic->spec_output = true;
    }
}

// One run of the "bumping" loop of §C.5.2.2 / §C.5.2.3 on spec_output. A
// picture the spec has output and that is no longer a reference has its
// storage buffer emptied (§C.5.2.4), so it stops counting towards fullness.
static void bump_while(std::vector<std::shared_ptr<Picture>>& pictures,
                       const Picture* exclude, const SPS& sps, bool check_fullness) {
    int tid = sps.sps_max_sub_layers_minus1;
    const auto& order = sps.sub_layer_ordering[tid];
    const int max_reorder = static_cast<int>(order.max_num_reorder_pics);
    const int max_dpb = static_cast<int>(order.max_dec_pic_buffering_minus1) + 1;
    const bool latency_on = order.max_latency_increase_plus1 != 0;
    const uint32_t max_latency = order.max_num_reorder_pics + order.max_latency_increase_plus1 - 1;
    auto waiting = [&](const Picture* p) {
        return p != exclude && p->needed_for_output && !p->spec_output;
    };
    while (true) {
        int n_waiting = 0, n_occupied = 0;
        bool latency_hit = false;
        Picture* first = nullptr;
        for (auto& sp : pictures) {
            Picture* p = sp.get();
            if (p == exclude) continue;
            if (waiting(p)) {
                n_waiting++;
                if (latency_on && p->pic_latency_count >= max_latency) latency_hit = true;
                if (!first || p->cvs_id < first->cvs_id ||
                    (p->cvs_id == first->cvs_id && p->poc < first->poc))
                    first = p;
            }
            if (p->is_reference() || waiting(p)) n_occupied++;
        }
        bool bump = n_waiting > max_reorder || latency_hit ||
                    (check_fullness && n_occupied >= max_dpb);
        if (!bump || !first) break;
        first->spec_output = true;
    }
}

void DPB::simulate_bumping_before_decode(const SPS& sps) {
    bump_while(pictures_, current_pic_, sps, /*check_fullness=*/true);
}

void DPB::simulate_bumping_after_decode(const SPS& sps) {
    // §C.5.2.3: when the current picture is output, the waiting pictures that
    // follow it in output order age by one; the current one starts at 0
    if (current_pic_ && current_pic_->needed_for_output) {
        for (auto& sp : pictures_) {
            Picture* p = sp.get();
            if (p != current_pic_ && p->needed_for_output && !p->spec_output &&
                p->cvs_id == current_pic_->cvs_id && p->poc > current_pic_->poc)
                p->pic_latency_count++;
        }
    }
    if (current_pic_) current_pic_->pic_latency_count = 0;
    bump_while(pictures_, nullptr, sps, /*check_fullness=*/false);
}

// ============================================================
// §8.3.2 — Decoding process for reference picture set
// ============================================================

void DPB::derive_rps(const SliceHeader& sh, const SPS& sps,
                      NalUnitType nal_type, int32_t picOrderCntVal) {
    int32_t MaxPicOrderCntLsb = 1 << (sps.log2_max_pic_order_cnt_lsb_minus4 + 4);
    bool isIRAP = is_irap(nal_type);
    bool isIDR = (nal_type == NalUnitType::IDR_W_RADL || nal_type == NalUnitType::IDR_N_LP);

    // §8.3.2: IRAP with NoRaslOutputFlag → mark all as unused. derive_poc ran
    // first and stored the value for this very picture, so read it rather than
    // deriving it a second time: this copy used to omit the opening-IRAP case,
    // which was harmless only while such an IRAP was always the first picture
    // and the DPB therefore empty. A stream that opens before its IRAP reaches
    // it with those earlier pictures marked as references.
    if (isIRAP && no_rasl_output_flag_) {
        for (auto& pic : pictures_) {
            if (pic.get() != current_pic_) {
                pic->used_for_short_term_ref = false;
                pic->used_for_long_term_ref = false;
            }
        }
    }

    // §8.3.2: Build 5 POC lists
    std::vector<int32_t> PocStCurrBefore, PocStCurrAfter, PocStFoll;
    std::vector<int32_t> PocLtCurr, PocLtFoll;
    std::vector<bool> CurrDeltaPocMsbPresentFlag, FollDeltaPocMsbPresentFlag;

    if (isIDR) {
        // §8.3.2: "all set to be empty"
        // Nothing to do
    } else {
        // §8.3.2 eq 8-5: derive short-term POC lists from active RPS
        const ShortTermRefPicSet* rps = sh.active_rps;
        if (!rps) {
            HEVC_LOG(PARSE, "WARNING: no active RPS for non-IDR picture%s", "");
            return;
        }

        // §8.3.2: CurrRpsIdx selects the RPS
        int NumNegativePics = rps->NumNegativePics;
        int NumPositivePics = rps->NumPositivePics;

        // Negative pictures (POC < current)
        for (int i = 0; i < NumNegativePics; i++) {
            int32_t poc = picOrderCntVal + rps->DeltaPocS0[i];
            HEVC_LOG(DPB, "RPS DeltaPocS0[%d]=%d → POC %d used=%d",
                    i, rps->DeltaPocS0[i], poc, rps->UsedByCurrPicS0[i]);
            if (rps->UsedByCurrPicS0[i])
                PocStCurrBefore.push_back(poc);
            else
                PocStFoll.push_back(poc);
        }

        // Positive pictures (POC > current)
        for (int i = 0; i < NumPositivePics; i++) {
            int32_t poc = picOrderCntVal + rps->DeltaPocS1[i];
            if (rps->UsedByCurrPicS1[i])
                PocStCurrAfter.push_back(poc);
            else
                PocStFoll.push_back(poc);
        }

        // §8.3.2 eq 8-5: Long-term references
        int numLtTotal = sh.num_long_term_sps + sh.num_long_term_pics;
        for (int i = 0; i < numLtTotal; i++) {
            int32_t pocLt = static_cast<int32_t>(sh.poc_lsb_lt[i]);
            if (sh.delta_poc_msb_present_flag[i]) {
                pocLt += picOrderCntVal
                         - static_cast<int32_t>(sh.DeltaPocMsbCycleLt[i]) * MaxPicOrderCntLsb
                         - (picOrderCntVal & (MaxPicOrderCntLsb - 1));
            }
            if (sh.used_by_curr_pic_lt_flag[i]) {
                PocLtCurr.push_back(pocLt);
                CurrDeltaPocMsbPresentFlag.push_back(sh.delta_poc_msb_present_flag[i]);
            } else {
                PocLtFoll.push_back(pocLt);
                FollDeltaPocMsbPresentFlag.push_back(sh.delta_poc_msb_present_flag[i]);
            }
        }
    }

    // §8.3.2 step 1: Build RefPicSetLtCurr and RefPicSetLtFoll (eq 8-6)
    ref_pic_set_lt_curr_.clear();
    for (size_t i = 0; i < PocLtCurr.size(); i++) {
        Picture* picX = nullptr;
        if (i < CurrDeltaPocMsbPresentFlag.size() && !CurrDeltaPocMsbPresentFlag[i])
            picX = find_by_poc_lsb(PocLtCurr[i], MaxPicOrderCntLsb);
        else
            picX = find_by_poc(PocLtCurr[i]);
        ref_pic_set_lt_curr_.push_back(picX);
    }

    ref_pic_set_lt_foll_.clear();
    for (size_t i = 0; i < PocLtFoll.size(); i++) {
        Picture* picX = nullptr;
        if (i < FollDeltaPocMsbPresentFlag.size() && !FollDeltaPocMsbPresentFlag[i])
            picX = find_by_poc_lsb(PocLtFoll[i], MaxPicOrderCntLsb);
        else
            picX = find_by_poc(PocLtFoll[i]);
        ref_pic_set_lt_foll_.push_back(picX);
    }

    // §8.3.2 step 2: Mark long-term pictures
    for (auto* pic : ref_pic_set_lt_curr_) {
        if (pic) {
            pic->used_for_short_term_ref = false;
            pic->used_for_long_term_ref = true;
        }
    }
    for (auto* pic : ref_pic_set_lt_foll_) {
        if (pic) {
            pic->used_for_short_term_ref = false;
            pic->used_for_long_term_ref = true;
        }
    }

    // §8.3.2 step 3: Build RefPicSetStCurr{Before,After} and RefPicSetStFoll (eq 8-7)
    ref_pic_set_st_curr_before_.clear();
    for (auto poc : PocStCurrBefore) {
        ref_pic_set_st_curr_before_.push_back(find_short_term_by_poc(poc));
    }

    ref_pic_set_st_curr_after_.clear();
    for (auto poc : PocStCurrAfter) {
        ref_pic_set_st_curr_after_.push_back(find_short_term_by_poc(poc));
    }

    ref_pic_set_st_foll_.clear();
    for (auto poc : PocStFoll) {
        ref_pic_set_st_foll_.push_back(find_short_term_by_poc(poc));
    }

    // §8.3.2 step 4: Mark all pictures not in any RPS list as "unused for reference"
    for (auto& pic : pictures_) {
        if (pic.get() == current_pic_) continue;

        bool inRPS = false;
        auto in_list = [&](const std::vector<Picture*>& list) {
            for (auto* p : list) if (p == pic.get()) return true;
            return false;
        };
        inRPS = in_list(ref_pic_set_st_curr_before_) ||
                in_list(ref_pic_set_st_curr_after_) ||
                in_list(ref_pic_set_st_foll_) ||
                in_list(ref_pic_set_lt_curr_) ||
                in_list(ref_pic_set_lt_foll_);

        if (!inRPS) {
            pic->used_for_short_term_ref = false;
            pic->used_for_long_term_ref = false;
        }
    }

    HEVC_LOG(PARSE, "RPS: StCurrBefore=%zu StCurrAfter=%zu StFoll=%zu LtCurr=%zu LtFoll=%zu",
             ref_pic_set_st_curr_before_.size(), ref_pic_set_st_curr_after_.size(),
             ref_pic_set_st_foll_.size(), ref_pic_set_lt_curr_.size(),
             ref_pic_set_lt_foll_.size());
}

// ============================================================
// §8.3.4 — Reference picture list construction
// ============================================================

void DPB::construct_ref_pic_lists(const SliceHeader& sh, const SPS& /*sps*/,
                                   const PPS& /*pps*/) {
    // Cleared before any early return: resetting per branch left L1 holding the
    // previous B slice's entries on a P slice, and every early return leaking state.
    ref_pic_list0_.clear();
    ref_pic_list1_.clear();

    if (sh.slice_type == SliceType::I) return;  // No ref lists for I slices

    int NumPocStCurrBefore = static_cast<int>(ref_pic_set_st_curr_before_.size());
    int NumPocStCurrAfter  = static_cast<int>(ref_pic_set_st_curr_after_.size());
    int NumPocLtCurr       = static_cast<int>(ref_pic_set_lt_curr_.size());
    int NumPicTotalCurr    = NumPocStCurrBefore + NumPocStCurrAfter + NumPocLtCurr;

    // The loops below would spin: no set to advance rIdx on. Rejected by the parser
    // (§7.4.7.1), but re-derived here and also 0 for SPS long-term refs — see #249.
    if (NumPicTotalCurr == 0) {
        HEVC_LOG(PARSE, "RefPicLists: NumPicTotalCurr == 0, no list built (slice_type=%d)",
                 static_cast<int>(sh.slice_type));
        return;
    }

    // §7.4.7.1 caps num_ref_idx at 14 and the parser enforces it, but this entry point
    // is public: clamp while still unsigned, converting first can overflow int.
    uint32_t maxIdxL0 = static_cast<uint32_t>(sh.list_entry_l0.size()) - 1;
    int numRefIdxL0 = static_cast<int>(std::min(sh.num_ref_idx_l0_active_minus1, maxIdxL0) + 1);

    // §8.3.4 eq 8-8: Build RefPicListTemp0
    int NumRpsCurrTempList0 = std::max<int>(numRefIdxL0, NumPicTotalCurr);
    std::vector<Picture*> RefPicListTemp0;
    {
        int rIdx = 0;
        while (rIdx < NumRpsCurrTempList0) {
            for (int i = 0; i < NumPocStCurrBefore && rIdx < NumRpsCurrTempList0; rIdx++, i++)
                RefPicListTemp0.push_back(ref_pic_set_st_curr_before_[i]);
            for (int i = 0; i < NumPocStCurrAfter && rIdx < NumRpsCurrTempList0; rIdx++, i++)
                RefPicListTemp0.push_back(ref_pic_set_st_curr_after_[i]);
            for (int i = 0; i < NumPocLtCurr && rIdx < NumRpsCurrTempList0; rIdx++, i++)
                RefPicListTemp0.push_back(ref_pic_set_lt_curr_[i]);
        }
    }

    // §8.3.4 eq 8-9: Build RefPicList0
    for (int rIdx = 0; rIdx < numRefIdxL0; rIdx++) {
        // §7.4.7.2 bounds list_entry and the parser rejects violations, so an index
        // past the end here reads as a missing reference rather than out of bounds.
        size_t idx = sh.ref_pic_list_modification_flag_l0
                         ? sh.list_entry_l0[rIdx]
                         : static_cast<size_t>(rIdx);
        Picture* pic = idx < RefPicListTemp0.size() ? RefPicListTemp0[idx] : nullptr;
        ref_pic_list0_.push_back({pic});
    }

    // §8.3.4 eq 8-10, 8-11: Build RefPicList1 (B slices only)
    if (sh.slice_type == SliceType::B) {
        uint32_t maxIdxL1 = static_cast<uint32_t>(sh.list_entry_l1.size()) - 1;
        int numRefIdxL1 = static_cast<int>(std::min(sh.num_ref_idx_l1_active_minus1, maxIdxL1) + 1);
        int NumRpsCurrTempList1 = std::max<int>(numRefIdxL1, NumPicTotalCurr);
        std::vector<Picture*> RefPicListTemp1;
        {
            int rIdx = 0;
            while (rIdx < NumRpsCurrTempList1) {
                // §8.3.4 eq 8-10: StCurrAfter FIRST (reversed order vs List0)
                for (int i = 0; i < NumPocStCurrAfter && rIdx < NumRpsCurrTempList1; rIdx++, i++)
                    RefPicListTemp1.push_back(ref_pic_set_st_curr_after_[i]);
                for (int i = 0; i < NumPocStCurrBefore && rIdx < NumRpsCurrTempList1; rIdx++, i++)
                    RefPicListTemp1.push_back(ref_pic_set_st_curr_before_[i]);
                for (int i = 0; i < NumPocLtCurr && rIdx < NumRpsCurrTempList1; rIdx++, i++)
                    RefPicListTemp1.push_back(ref_pic_set_lt_curr_[i]);
            }
        }

        for (int rIdx = 0; rIdx < numRefIdxL1; rIdx++) {
            size_t idx = sh.ref_pic_list_modification_flag_l1
                             ? sh.list_entry_l1[rIdx]
                             : static_cast<size_t>(rIdx);
            Picture* pic = idx < RefPicListTemp1.size() ? RefPicListTemp1[idx] : nullptr;
            ref_pic_list1_.push_back({pic});
        }
    }

    HEVC_LOG(PARSE, "RefPicLists: L0=%zu entries, L1=%zu entries",
             ref_pic_list0_.size(), ref_pic_list1_.size());
    for (size_t i = 0; i < ref_pic_list0_.size(); i++) {
        [[maybe_unused]] auto* p = ref_pic_list0_[i].pic;
        HEVC_LOG(PARSE, "  L0[%zu] = POC %d", i, p ? p->poc : -999);
    }
    for (size_t i = 0; i < ref_pic_list1_.size(); i++) {
        [[maybe_unused]] auto* p = ref_pic_list1_[i].pic;
        HEVC_LOG(PARSE, "  L1[%zu] = POC %d", i, p ? p->poc : -999);
    }
}

// ============================================================
// §8.3.5 — Collocated picture and no backward prediction flag
// ============================================================

void DPB::derive_colpic(const SliceHeader& sh) {
    col_pic_ = nullptr;
    no_backward_pred_flag_ = false;

    if (!sh.slice_temporal_mvp_enabled_flag) return;
    if (sh.slice_type == SliceType::I) return;

    // §8.3.5: derive ColPic
    if (sh.slice_type == SliceType::B && !sh.collocated_from_l0_flag) {
        col_pic_ = ref_pic_list1(sh.collocated_ref_idx);
    } else {
        col_pic_ = ref_pic_list0(sh.collocated_ref_idx);
    }

    // §8.3.5: derive NoBackwardPredFlag
    // "If DiffPicOrderCnt(aPic, CurrPic) <= 0 for each picture aPic in
    //  RefPicList0 or RefPicList1 → NoBackwardPredFlag = 1"
    no_backward_pred_flag_ = true;
    if (current_pic_) {
        for (auto& entry : ref_pic_list0_) {
            if (entry.pic && entry.pic->poc > current_pic_->poc) {
                no_backward_pred_flag_ = false;
                break;
            }
        }
        if (no_backward_pred_flag_) {
            for (auto& entry : ref_pic_list1_) {
                if (entry.pic && entry.pic->poc > current_pic_->poc) {
                    no_backward_pred_flag_ = false;
                    break;
                }
            }
        }
    }

    HEVC_LOG(PARSE, "ColPic: POC %d, NoBackwardPredFlag=%d",
             col_pic_ ? col_pic_->poc : -999, no_backward_pred_flag_);
}

// ============================================================
// DPB management
// ============================================================

Picture* DPB::alloc_picture(int width, int height, ChromaFormat fmt,
                             int bd_luma, int bd_chroma) {
    // §C.5.2.2 — free storage buffers that are neither reference nor pending
    // output before growing the DPB. This only has something to reclaim once
    // the caller has bumped pictures out (drain/flush): a caller that feeds a
    // whole segment before draining keeps every picture alive.
    evict_unused();

    auto pic = std::make_shared<Picture>();
    pic->allocate(width, height, fmt, bd_luma, bd_chroma);
    pictures_.push_back(pic);
    current_pic_ = pic.get();
    allocations_++;
    return current_pic_;
}

void DPB::discard_current() {
    if (!current_pic_) return;
    const Picture* failed = current_pic_;
    pictures_.erase(std::remove_if(pictures_.begin(), pictures_.end(),
                                   [failed](const auto& p) { return p.get() == failed; }),
                    pictures_.end());
    current_pic_ = nullptr;
    col_pic_ = nullptr;
}

void DPB::mark_current_as_short_term_ref() {
    // §8.1 step 4: "the current decoded picture ... is marked as
    //  'used for short-term reference'"
    if (current_pic_) {
        current_pic_->used_for_short_term_ref = true;
        current_pic_->used_for_long_term_ref = false;
    }
}

std::vector<Picture*> DPB::get_output_pictures() {
    // Simplified bumping: return all pictures marked for output, in POC order
    std::vector<Picture*> out;
    for (auto& pic : pictures_) {
        if (pic->needed_for_output) {
            out.push_back(pic.get());
        }
    }
    // Sort by CVS (GOP) first, then by POC within each CVS
    std::sort(out.begin(), out.end(),
              [](const Picture* a, const Picture* b) {
                  if (a->cvs_id != b->cvs_id) return a->cvs_id < b->cvs_id;
                  return a->poc < b->poc;
              });
    // Mark as output
    for (auto* pic : out) {
        pic->needed_for_output = false;
    }
    return out;
}

// ============================================================
// §C.5.2.4 — "Bumping" process
// ============================================================
// 1. Select the picture with the smallest PicOrderCntVal that is
//    marked as "needed for output".
// 2. Output it and mark as "not needed for output".
// 3. If the picture storage buffer is also "unused for reference",
//    it is emptied (handled by evict_unused).

Picture* DPB::bump(bool skip_current) {
    // §C.5.2.4 step 1: select the picture with the smallest PicOrderCntVal
    // that is marked as "needed for output".
    // Within multiple CVS, earlier CVS pictures are output first.
    Picture* smallest = nullptr;
    for (auto& pic : pictures_) {
        if (skip_current && pic.get() == current_pic_) continue;
        if (!pic->needed_for_output) continue;
        if (!smallest ||
            pic->cvs_id < smallest->cvs_id ||
            (pic->cvs_id == smallest->cvs_id && pic->poc < smallest->poc)) {
            smallest = pic.get();
        }
    }
    if (smallest) {
        smallest->needed_for_output = false;  // §C.5.2.4 step 2
    }
    return smallest;
}

// ============================================================
// §C.5.2.2 / §C.5.2.3 — Drain (incremental bumping)
// ============================================================
// Bumps pictures while any of the following conditions are true:
// - The number of pictures marked "needed for output" >
//   sps_max_num_reorder_pics[HighestTid]
// - The number of pictures in the DPB >=
//   sps_max_dec_pic_buffering_minus1[HighestTid] + 1
// - sps_max_latency_increase_plus1 != 0 and a picture has
//   PicLatencyCount >= SpsMaxLatencyPictures
//
// Note: PicLatencyCount tracking is not implemented (would require
// per-picture counter incremented at each subsequent picture decode).
// For most real-world streams, the reorder_pics and DPB size conditions
// are sufficient. Latency-based bumping is a conformance refinement
// that can be added later if needed.
//
// Two details decide whether output comes out in display order:
//
// 1. §C.5.2.2 runs *before* the current picture is stored in the DPB. We are
//    called after feed() decoded it, so both counts must skip current_pic_ —
//    otherwise every condition fires one picture early and bumps a picture
//    whose lower-POC neighbours are not decoded yet.
// 2. The "DPB is full" condition counts *occupied storage buffers*. Bumping
//    empties the buffer of a picture that is no longer a reference (§C.5.2.4
//    step 3), so that count must fall as we bump. Counting pictures_ instead
//    would keep the condition true for the whole loop — it never shrinks,
//    since eviction is deferred to alloc_picture to keep drained pointers
//    valid — and drain the entire DPB in decode order.

std::vector<Picture*> DPB::drain(const SPS& sps) {
    std::vector<Picture*> out;

    // §C.5.2.2: use HighestTid = sps_max_sub_layers_minus1
    int tid = sps.sps_max_sub_layers_minus1;
    int max_reorder = static_cast<int>(sps.sub_layer_ordering[tid].max_num_reorder_pics);
    int max_dpb_size = static_cast<int>(sps.sub_layer_ordering[tid].max_dec_pic_buffering_minus1) + 1;

    // Pictures already in the DPB when §C.5.2.2 is evaluated — the current
    // picture is not one of them.
    auto count_needed_for_output = [this]() {
        int count = 0;
        for (auto& pic : pictures_) {
            if (pic.get() != current_pic_ && pic->needed_for_output) count++;
        }
        return count;
    };

    // Storage buffers still held: a picture that is neither a reference nor
    // pending output is emptied (§C.5.2.4 step 3) and no longer counts.
    auto count_occupied = [this]() {
        int count = 0;
        for (auto& pic : pictures_) {
            if (pic.get() != current_pic_ &&
                (pic->is_reference() || pic->needed_for_output)) count++;
        }
        return count;
    };

    // §C.5.2.2: bump while conditions are met
    while (true) {
        bool should_bump = false;

        // Condition 1: too many pictures waiting for output
        if (count_needed_for_output() > max_reorder) {
            should_bump = true;
        }

        // Condition 2: DPB is full
        if (count_occupied() >= max_dpb_size) {
            if (count_needed_for_output() > 0) {
                should_bump = true;
            }
        }

        if (!should_bump) break;

        // Skip the current picture: the counters above exclude it, so bumping
        // it would output a picture without making either count fall.
        Picture* pic = bump(/*skip_current=*/true);
        if (!pic) break;
        out.push_back(pic);

        // NOTE: Do NOT evict here — the returned raw pointers must stay valid
        // until the next feed() call. alloc_picture() handles eviction.
    }

    return out;
}

// ============================================================
// Flush — output ALL remaining pictures (end of stream)
// ============================================================

std::vector<Picture*> DPB::flush() {
    std::vector<Picture*> out;

    // Bump all pictures marked as "needed for output", in POC order
    while (true) {
        Picture* pic = bump();
        if (!pic) break;
        out.push_back(pic);
    }

    // NOTE: Do NOT evict here — raw pointers must stay valid.
    return out;
}

// ============================================================
// Evict unused — remove pictures that are neither ref nor output
// ============================================================

void DPB::evict_unused() {
    pictures_.erase(
        std::remove_if(pictures_.begin(), pictures_.end(),
            [this](const std::shared_ptr<Picture>& p) {
                // Don't evict the current picture being decoded
                if (p.get() == current_pic_) return false;
                return !p->is_reference() && !p->needed_for_output;
            }),
        pictures_.end());
}

// ============================================================
// Helpers
// ============================================================

Picture* DPB::find_short_term_by_poc(int32_t poc) const {
    for (auto& pic : pictures_) {
        if (pic.get() != current_pic_ && pic->used_for_short_term_ref && pic->poc == poc)
            return pic.get();
    }
    return nullptr;
}

Picture* DPB::find_by_poc(int32_t poc) const {
    for (auto& pic : pictures_) {
        if (pic.get() != current_pic_ && pic->is_reference() && pic->poc == poc)
            return pic.get();
    }
    return nullptr;
}

Picture* DPB::find_by_poc_lsb(int32_t poc_lsb, int32_t max_poc_lsb) const {
    for (auto& pic : pictures_) {
        if (pic.get() != current_pic_ && pic->is_reference() &&
            (pic->poc & (max_poc_lsb - 1)) == poc_lsb)
            return pic.get();
    }
    return nullptr;
}

} // namespace hevc
