// Per-picture error containment (#459): a picture that fails to decode is
// dropped, not the buffer it came in. The pictures after it, which may
// reference it, are skipped until the next IRAP picture; the decoder counts
// both, and a call fails only when it decoded nothing and dropped something.
//
// full_qcif_10f.265 is VPS, SPS, PPS, then one slice per picture: IDR, CRA,
// then eight trailing pictures. A slice reduced to its 2-byte NAL header is
// the damage the issue describes; read before the picture ahead of it was
// decoded, it used to abort that picture too.

#include <gtest/gtest.h>

#include <cstdint>
#include <fstream>
#include <vector>

#include "bitstream/nal_unit.h"
#include "decoding/decoder.h"

using namespace hevc;

namespace {

std::vector<uint8_t> read_file(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    return {std::istreambuf_iterator<char>(f), {}};
}

// The fixture's NAL units, each without its start code
std::vector<std::vector<uint8_t>> fixture_nals() {
    const auto data = read_file(FIXTURES_DIR "/full_qcif_10f.265");
    NalParser parser;
    std::vector<std::vector<uint8_t>> out;
    for (const auto& nal : parser.parse(data.data(), data.size())) {
        out.emplace_back(data.begin() + static_cast<long>(nal.offset),
                         data.begin() + static_cast<long>(nal.offset + nal.size));
    }
    return out;
}

constexpr size_t kIdr = 3;      // first picture
constexpr size_t kFirstTrail = 5;
constexpr size_t kPictures = 10;

std::vector<uint8_t> annexb(const std::vector<std::vector<uint8_t>>& nals) {
    std::vector<uint8_t> out;
    for (const auto& n : nals) {
        out.insert(out.end(), {0, 0, 0, 1});
        out.insert(out.end(), n.begin(), n.end());
    }
    return out;
}

// The NAL cut down to its 2-byte header
std::vector<uint8_t> header_only(const std::vector<uint8_t>& nal) {
    return {nal.begin(), nal.begin() + 2};
}

}  // namespace

TEST(ErrorContainment, FixtureLayout) {
    const auto nals = fixture_nals();
    ASSERT_EQ(nals.size(), 3 + kPictures);
    EXPECT_EQ((nals[kIdr][0] >> 1) & 0x3F, 20);         // IDR_N_LP
    EXPECT_EQ((nals[kIdr + 1][0] >> 1) & 0x3F, 21);     // CRA
    EXPECT_EQ((nals[kFirstTrail][0] >> 1) & 0x3F, 1);   // TRAIL_R
}

TEST(ErrorContainment, KeepsThePictureBeforeAHeaderOnlySlice) {
    auto nals = fixture_nals();
    std::vector<std::vector<uint8_t>> stream(nals.begin(), nals.begin() + kIdr + 1);
    stream.push_back(header_only(nals[kFirstTrail]));
    const auto data = annexb(stream);

    Decoder dec;
    EXPECT_EQ(dec.decode(data.data(), data.size()), DecodeStatus::OK);
    EXPECT_EQ(dec.output_pictures().size(), 1u);
    EXPECT_EQ(dec.dropped_pictures(), 1u);
}

TEST(ErrorContainment, SkipsToTheNextIrapAfterAFailure) {
    auto nals = fixture_nals();
    // Damage the first trailing picture: the seven after it reference it
    // and are skipped. The second copy opens with an IDR, where decoding
    // resumes.
    auto damaged = nals;
    damaged[kFirstTrail] = header_only(nals[kFirstTrail]);
    auto stream = damaged;
    stream.insert(stream.end(), nals.begin(), nals.end());
    const auto data = annexb(stream);

    Decoder dec;
    EXPECT_EQ(dec.decode(data.data(), data.size()), DecodeStatus::OK);
    // IDR and CRA of the first copy, all ten pictures of the second
    EXPECT_EQ(dec.output_pictures().size(), 2 + kPictures);
    EXPECT_EQ(dec.dropped_pictures(), kPictures - 2);
}

TEST(ErrorContainment, KeepsTheBufferAfterATruncatedSliceHeader) {
    auto nals = fixture_nals();
    // Three bytes: the NAL header and the first byte of the slice header, so
    // parsing it runs past the end of the data.
    auto damaged = nals;
    damaged[kFirstTrail].resize(3);
    auto stream = damaged;
    stream.insert(stream.end(), nals.begin(), nals.end());
    const auto data = annexb(stream);

    Decoder dec;
    EXPECT_EQ(dec.decode(data.data(), data.size()), DecodeStatus::OK);
    EXPECT_EQ(dec.output_pictures().size(), 2 + kPictures);
    EXPECT_EQ(dec.dropped_pictures(), kPictures - 2);
}

TEST(ErrorContainment, FailsACallThatDecodedNothing) {
    auto nals = fixture_nals();
    Decoder dec;
    const auto params = annexb({nals.begin(), nals.begin() + kIdr});
    EXPECT_EQ(dec.feed(params.data(), params.size()), DecodeStatus::OK);

    const auto broken = annexb({header_only(nals[kIdr])});
    EXPECT_EQ(dec.feed(broken.data(), broken.size()), DecodeStatus::ERROR);
    EXPECT_EQ(dec.dropped_pictures(), 1u);
}

// One picture per feed(), as the transcoder and the Mediabunny plugin call
// it: each skipped picture fails its own call, so none goes missing silently,
// and the next IRAP decodes.
TEST(ErrorContainment, FeedFailsEachPictureUntilTheNextIrap) {
    auto nals = fixture_nals();
    Decoder dec;
    auto feed = [&dec](const std::vector<uint8_t>& nal) {
        const auto chunk = annexb({nal});
        return dec.feed(chunk.data(), chunk.size());
    };

    for (size_t i = 0; i < kFirstTrail; i++) EXPECT_EQ(feed(nals[i]), DecodeStatus::OK);
    EXPECT_EQ(feed(header_only(nals[kFirstTrail])), DecodeStatus::ERROR);
    for (size_t i = kFirstTrail + 1; i < nals.size(); i++) {
        EXPECT_EQ(feed(nals[i]), DecodeStatus::ERROR) << "NAL " << i;
    }
    EXPECT_EQ(dec.dropped_pictures(), kPictures - 2);

    for (size_t i = 0; i <= kIdr; i++) EXPECT_EQ(feed(nals[i]), DecodeStatus::OK);
    EXPECT_EQ(dec.dropped_pictures(), kPictures - 2);
}

TEST(ErrorContainment, HealthyStreamDropsNothing) {
    const auto data = annexb(fixture_nals());
    Decoder dec;
    EXPECT_EQ(dec.decode(data.data(), data.size()), DecodeStatus::OK);
    EXPECT_EQ(dec.output_pictures().size(), kPictures);
    EXPECT_EQ(dec.dropped_pictures(), 0u);
}


// DBLK_E_VIXS_2.265: three slices per picture, one IRAP (the first picture).
// Cutting the second slice of the second picture short fails its header
// after the picture was allocated: it must leave the DPB, not be output
// half-decoded.
TEST(ErrorContainment, RemovesAPictureThatFailedAfterAllocation) {
    const auto data = read_file(FIXTURES_DIR "/DBLK_E_VIXS_2.265");
    NalParser parser;
    std::vector<std::vector<uint8_t>> nals;
    for (const auto& nal : parser.parse(data.data(), data.size())) {
        nals.emplace_back(data.begin() + static_cast<long>(nal.offset),
                          data.begin() + static_cast<long>(nal.offset + nal.size));
    }
    ASSERT_EQ(nals.size(), 27u);
    const size_t second_slice = 3 + 3 + 1;  // params, picture 1, slice 1 of picture 2
    ASSERT_EQ(nals[second_slice][2] & 0x80, 0) << "must not open a picture";
    nals[second_slice].resize(3);
    const auto stream = annexb(nals);

    Decoder dec;
    EXPECT_EQ(dec.decode(stream.data(), stream.size()), DecodeStatus::OK);
    // The IRAP alone; picture 2 failed and the six after it were skipped
    EXPECT_EQ(dec.output_pictures().size(), 1u);
    EXPECT_EQ(dec.dropped_pictures(), 7u);
    EXPECT_EQ(dec.dpb().pictures().size(), 1u);
}

// The same damage fed one picture per call with a drain after each, as the
// transcoder does: pictures drained before the failure may be evicted when
// the failed one is allocated, and it must still never come out.
TEST(ErrorContainment, NeverOutputsAFailedPictureOnTheFeedPath) {
    const auto data = read_file(FIXTURES_DIR "/DBLK_E_VIXS_2.265");
    NalParser parser;
    std::vector<std::vector<uint8_t>> nals;
    for (const auto& nal : parser.parse(data.data(), data.size())) {
        nals.emplace_back(data.begin() + static_cast<long>(nal.offset),
                          data.begin() + static_cast<long>(nal.offset + nal.size));
    }
    ASSERT_EQ(nals.size(), 27u);
    const size_t failed_picture = 4;  // 0-based, after three slices each
    nals[3 + 3 * failed_picture + 1].resize(3);

    Decoder dec;
    const auto params = annexb({nals.begin(), nals.begin() + 3});
    ASSERT_EQ(dec.feed(params.data(), params.size()), DecodeStatus::OK);

    size_t output = 0;
    for (size_t p = 0; p < 8; p++) {
        const auto pic = annexb({nals.begin() + 3 + 3 * static_cast<long>(p),
                                 nals.begin() + 6 + 3 * static_cast<long>(p)});
        const auto status = dec.feed(pic.data(), pic.size());
        EXPECT_EQ(status, p < failed_picture ? DecodeStatus::OK : DecodeStatus::ERROR) << "picture " << p;
        output += dec.drain().size();
    }
    output += dec.flush().size();
    EXPECT_EQ(output, failed_picture);
    EXPECT_EQ(dec.dropped_pictures(), 8 - failed_picture);
}

// Resuming at a CRA: the pictures decoded before the failure and still
// pending output are output, not dropped as a CRA after an EOS drops them.
TEST(ErrorContainment, ResumingAtACraKeepsThePicturesPendingOutput) {
    auto nals = fixture_nals();
    std::vector<std::vector<uint8_t>> stream(nals.begin(), nals.begin() + kIdr + 1);
    stream.push_back(header_only(nals[kFirstTrail]));
    stream.push_back(nals[kIdr + 1]);  // the CRA
    const auto data = annexb(stream);

    Decoder dec;
    EXPECT_EQ(dec.decode(data.data(), data.size()), DecodeStatus::OK);
    EXPECT_EQ(dec.output_pictures().size(), 2u);  // IDR and CRA
    EXPECT_TRUE(dec.take_suppressed_pictures().empty());
    EXPECT_EQ(dec.dropped_pictures(), 1u);
}

// An SPS cut short throws while it parses. It no longer aborts the buffer: the parameter sets
// and pictures after it still decode.
TEST(ErrorContainment, GoesOnAfterAParameterSetThatDoesNotParse) {
    auto nals = fixture_nals();
    auto stream = nals;
    auto cut_sps = nals[1];
    cut_sps.resize(6);  // runs out inside profile_tier_level
    stream.push_back(cut_sps);
    stream.insert(stream.end(), nals.begin(), nals.end());
    const auto data = annexb(stream);

    Decoder dec;
    EXPECT_EQ(dec.decode(data.data(), data.size()), DecodeStatus::OK);
    EXPECT_EQ(dec.output_pictures().size(), 2 * kPictures);
    EXPECT_EQ(dec.dropped_pictures(), 0u);
}

// A three-slice picture whose second slice is cut to its NAL header: the
// first slice alone covers a third of the picture, which must not be output
// as if it were whole nor kept as a reference (#459 review).
TEST(ErrorContainment, DropsAPictureWhoseSlicesStopShort) {
    const auto data = read_file(FIXTURES_DIR "/DBLK_E_VIXS_2.265");
    NalParser parser;
    std::vector<std::vector<uint8_t>> nals;
    for (const auto& nal : parser.parse(data.data(), data.size())) {
        nals.emplace_back(data.begin() + static_cast<long>(nal.offset),
                          data.begin() + static_cast<long>(nal.offset + nal.size));
    }
    ASSERT_EQ(nals.size(), 27u);
    nals[3 + 3 + 1] = header_only(nals[3 + 3 + 1]);  // picture 2, slice 2
    const auto stream = annexb(nals);

    Decoder dec;
    EXPECT_EQ(dec.decode(stream.data(), stream.size()), DecodeStatus::OK);
    EXPECT_EQ(dec.output_pictures().size(), 1u);  // the IRAP alone
    EXPECT_EQ(dec.dpb().pictures().size(), 1u);
}

// A slice lost in the middle of a picture leaves a gap before the next one
TEST(ErrorContainment, DropsAPictureWithAMissingMiddleSlice) {
    const auto data = read_file(FIXTURES_DIR "/DBLK_E_VIXS_2.265");
    NalParser parser;
    std::vector<std::vector<uint8_t>> nals;
    for (const auto& nal : parser.parse(data.data(), data.size())) {
        nals.emplace_back(data.begin() + static_cast<long>(nal.offset),
                          data.begin() + static_cast<long>(nal.offset + nal.size));
    }
    ASSERT_EQ(nals.size(), 27u);
    nals.erase(nals.begin() + 3 + 3 + 1);  // picture 2 loses its slice 2
    const auto stream = annexb(nals);

    Decoder dec;
    EXPECT_EQ(dec.decode(stream.data(), stream.size()), DecodeStatus::OK);
    EXPECT_EQ(dec.output_pictures().size(), 1u);
    EXPECT_EQ(dec.dpb().pictures().size(), 1u);
}
