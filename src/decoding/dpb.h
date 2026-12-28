#pragma once

// Decoded Picture Buffer — spec §8.3
// POC derivation (§8.3.1), RPS derivation (§8.3.2),
// Ref picture list construction (§8.3.4), ColPic derivation (§8.3.5)

#include <cstdint>
#include <vector>
#include <memory>

#include "common/picture.h"
#include "syntax/sps.h"
#include "syntax/slice_header.h"

namespace hevc {

struct PPS;

// Reference Picture List entry — pointer to a decoded picture in the DPB
struct RefPicListEntry {
    Picture* pic = nullptr;  // nullptr = "no reference picture"
};

// Decoded Picture Buffer
class DPB {
public:
    DPB() = default;

    // ============================================================
    // §8.3.1 — POC derivation
    // ============================================================
    // Returns PicOrderCntVal for the current picture.
    // Must be called once per picture, after slice header parsing.
    int32_t derive_poc(const SliceHeader& sh, const SPS& sps,
                       NalUnitType nal_type, uint8_t nuh_temporal_id);

    // §8.1: an end-of-sequence (or end-of-bitstream) NAL unit. The next IRAP
    // opens a new coded video sequence, with NoRaslOutputFlag = 1.
    void end_of_sequence();
    // After a picture failed: the next IRAP opens decoding again, as the first
    // one of the bitstream does (NoRaslOutputFlag = 1), but unlike after an EOS
    // a CRA there outputs the pictures still pending instead of dropping them.
    void resync_at_next_irap() { cvs_start_pending_ = true; }

    // §C.5.2.2 NoOutputOfPriorPicsFlag of the picture derive_poc last ran on.
    bool no_output_of_prior_pics() const { return no_output_of_prior_pics_; }

    // §C.5.2.2 with NoOutputOfPriorPicsFlag = 1: the pictures still pending
    // output are emptied without output. Called before the current picture is
    // allocated. Returns the pictures dropped, so the caller can report them.
    std::vector<Picture*> discard_prior_output();

    // §C.5.2.2 with NoOutputOfPriorPicsFlag = 0: every picture still pending is
    // output before the IRAP.
    void output_all_prior();

    // §C.5.2.2, before the current picture is decoded (after its RPS), and
    // §C.5.2.3, after: mark spec_output on the pictures the spec's bumping
    // process outputs at that point.
    void simulate_bumping_before_decode(const SPS& sps);
    void simulate_bumping_after_decode(const SPS& sps);

    // ============================================================
    // §8.3.2 — RPS derivation + picture marking
    // ============================================================
    // Derives the 5 RPS lists, marks pictures in the DPB.
    // Must be called once per picture, after POC derivation.
    void derive_rps(const SliceHeader& sh, const SPS& sps,
                    NalUnitType nal_type, int32_t picOrderCntVal);

    // ============================================================
    // §8.3.4 — Reference picture list construction
    // ============================================================
    // Builds RefPicList0 and (for B slices) RefPicList1.
    // Must be called at the beginning of each P or B slice.
    void construct_ref_pic_lists(const SliceHeader& sh, const SPS& sps,
                                 const PPS& pps);

    // ============================================================
    // §8.3.5 — Collocated picture + NoBackwardPredFlag
    // ============================================================
    void derive_colpic(const SliceHeader& sh);

    // ============================================================
    // DPB management
    // ============================================================

    // Allocate a new picture in the DPB for decoding
    Picture* alloc_picture(int width, int height, ChromaFormat fmt,
                           int bd_luma, int bd_chroma);

    // Mark current picture as short-term reference after decoding (§8.1 step 4)
    void mark_current_as_short_term_ref();

    // Remove the current picture, which failed to decode: it is neither
    // output nor kept as a reference.
    void discard_current();

    // Pictures allocated so far. Tells whether a decode allocated one: the
    // current picture's address cannot, since a new picture may reuse the
    // storage of one evicted just before it.
    uint64_t allocations() const { return allocations_; }

    // Output and bumping process (§C.5 simplified — legacy batch mode)
    // Returns pictures that should be output (in POC order)
    std::vector<Picture*> get_output_pictures();

    // ============================================================
    // §C.5.2 — Incremental output (bumping process)
    // ============================================================

    // §C.5.2.4 — "Bumping" process: output the picture with smallest POC
    // that is marked as "needed for output". Returns nullptr if no picture to bump.
    // skip_current leaves the picture being decoded out of the selection:
    // §C.5.2.2 runs before it is stored, so drain() must not pick it, while
    // flush() at end of stream must.
    Picture* bump(bool skip_current = false);

    // §C.5.2.2/C.5.2.3 — Drain: bump pictures while bumping conditions are met.
    // Uses sps_max_num_reorder_pics and sps_max_dec_pic_buffering_minus1 from the active SPS.
    // Returns newly output pictures in display order.
    std::vector<Picture*> drain(const SPS& sps);

    // Flush: output ALL remaining pictures marked as "needed for output", in POC order.
    // Called at end-of-stream.
    std::vector<Picture*> flush();

    // Remove pictures from DPB that are neither reference nor needed for output.
    // §C.5.2.4 step 3 + §C.5.2.2
    void evict_unused();

    // Get all stored pictures (for external access)
    const std::vector<std::shared_ptr<Picture>>& pictures() const { return pictures_; }

    // Access ref pic lists (valid after construct_ref_pic_lists)
    // A negative index reaches here from any caller whose refIdx defaults to -1.
    Picture* ref_pic_list0(int idx) const {
        return (idx >= 0 && idx < static_cast<int>(ref_pic_list0_.size()))
               ? ref_pic_list0_[idx].pic : nullptr;
    }
    Picture* ref_pic_list1(int idx) const {
        return (idx >= 0 && idx < static_cast<int>(ref_pic_list1_.size()))
               ? ref_pic_list1_[idx].pic : nullptr;
    }
    int num_ref_list0() const { return static_cast<int>(ref_pic_list0_.size()); }
    int num_ref_list1() const { return static_cast<int>(ref_pic_list1_.size()); }

    // Collocated picture (valid after derive_colpic)
    Picture* col_pic() const { return col_pic_; }
    bool no_backward_pred_flag() const { return no_backward_pred_flag_; }

    // Current picture being decoded
    Picture* current_pic() const { return current_pic_; }

    // NoRaslOutputFlag of the IRAP currently in effect — the last one in decode
    // order. §8.1 needs it on every RASL picture that follows, long after the
    // IRAP itself was decoded, and derive_poc is the one place that derives it.
    bool no_rasl_output_flag() const { return no_rasl_output_flag_; }

private:
    // DPB storage
    std::vector<std::shared_ptr<Picture>> pictures_;
    Picture* current_pic_ = nullptr;
    uint64_t allocations_ = 0;

    // POC state (§8.3.1) — "prevTid0Pic" values
    int32_t prev_poc_lsb_ = 0;
    int32_t prev_poc_msb_ = 0;
    // Carried from the last IRAP decoded, for the RASL pictures that follow it.
    // True until one is: with no IRAP decoded, a RASL picture has no references
    // at all, which is the situation §8.1 suppresses. A stream that opens on an
    // IRAP — every aligned segment — overwrites this before any RASL is reached,
    // so the initial value only decides what happens to pictures that precede
    // the first IRAP.
    bool no_rasl_output_flag_ = true;

    // No IRAP has opened a coded video sequence yet, so the next one does.
    // §8.1 names three cases where an IRAP takes NoRaslOutputFlag = 1; this
    // covers the first IRAP to open decoding and the first IRAP after an
    // end-of-sequence NAL. HandleCraAsBlaFlag has no way into the API at all.
    //
    // It replaced first_picture_, which fell on the first picture of any kind
    // and stayed down: a decoder handed a segment that opens before its IRAP —
    // what a seek to a non-aligned segment produces — reached that IRAP with
    // the flag already spent, and showed a RASL set whose references were never
    // decoded. Nothing else read that flag, so it is gone.
    bool cvs_start_pending_ = true;

    // An end-of-sequence NAL came since the last IRAP. Kept apart from
    // cvs_start_pending_: §C.5.2.2 forces NoOutputOfPriorPicsFlag on a CRA
    // that follows one, not on the CRA that opens the bitstream.
    bool after_eos_ = false;
    bool no_output_of_prior_pics_ = false;

    // RPS lists (§8.3.2) — pictures from the DPB
    // "StCurrBefore" = short-term, used by current, POC < current
    std::vector<Picture*> ref_pic_set_st_curr_before_;
    std::vector<Picture*> ref_pic_set_st_curr_after_;
    std::vector<Picture*> ref_pic_set_st_foll_;
    std::vector<Picture*> ref_pic_set_lt_curr_;
    std::vector<Picture*> ref_pic_set_lt_foll_;

    // Ref pic lists (§8.3.4)
    std::vector<RefPicListEntry> ref_pic_list0_;
    std::vector<RefPicListEntry> ref_pic_list1_;

    // Collocated picture (§8.3.5)
    Picture* col_pic_ = nullptr;
    bool no_backward_pred_flag_ = false;

    // Helper: find picture in DPB by POC
    Picture* find_short_term_by_poc(int32_t poc) const;
    Picture* find_by_poc(int32_t poc) const;
    Picture* find_by_poc_lsb(int32_t poc_lsb, int32_t max_poc_lsb) const;
};

} // namespace hevc
