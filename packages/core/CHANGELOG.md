# @hevcjs/core

## 1.10.0

### Minor Changes

- [#453](https://github.com/lid-labs/hevc.js/pull/453) [`6b649c9`](https://github.com/lid-labs/hevc.js/commit/6b649c9d43daa0d31ce02a5688e04eb01d486911) Thanks [@privaloops](https://github.com/privaloops)! - Keep a transcoded segment at its source length when the H.264 encoder drops frames. Chrome's hardware encoder on macOS returns fewer chunks than frames in realtime mode at tight bitrates, with no error ([#442](https://github.com/lid-labs/hevc.js/issues/442)). Chunks are now paired with their frames by timestamp instead of by index, so the picture before a dropped frame holds the screen in its place instead of every later sample shifting by one slot. Drops are logged, and counted in a new optional `droppedFrames` field of `SegmentPerfStat`.

- [#462](https://github.com/lid-labs/hevc.js/pull/462) [`4da8d56`](https://github.com/lid-labs/hevc.js/commit/4da8d560a63374e53d9ca32a189feca5c7c866a8) Thanks [@privaloops](https://github.com/privaloops)! - A picture that fails to decode no longer discards the whole buffer passed to `decode()` or `feed()`: it is dropped, the pictures after it are skipped until the next IRAP picture, and the rest of the buffer is decoded ([#459](https://github.com/lid-labs/hevc.js/issues/459)). A call throws only when it decoded no picture and dropped at least one. New `HEVCDecoder.droppedPictures` (and `hevc_decoder_get_dropped_picture_count()` in the C API) counts the dropped pictures, to tell a damaged stream from a healthy one.

### Patch Changes

- [#460](https://github.com/lid-labs/hevc.js/pull/460) [`377a4ac`](https://github.com/lid-labs/hevc.js/commit/377a4ace5add82e2056ed2d5484ac4f5e0aeeedd) Thanks [@privaloops](https://github.com/privaloops)! - Clamp substream seeks to the end of the slice data. Entry point offsets past the data could wrap on the WASM build's 32-bit `size_t` and make the bitstream reader load up to 8 bytes from outside its buffer; such seeks now stop at the end, as on a truncated stream.

- [#445](https://github.com/lid-labs/hevc.js/pull/445) [`fbf0394`](https://github.com/lid-labs/hevc.js/commit/fbf03940f35141cf2b519c4be64ab5147e88d221) Thanks [@privaloops](https://github.com/privaloops)! - Transcoding 8-bit HEVC no longer widens every sample to 16 bits and back before H.264 encoding: the decoder copies 8-bit pictures straight into the I420 buffer the encoder hands to `VideoFrame`. About 15 to 20% less time per frame at 720p and 1080p on Chromium. The public API is unchanged.

- [#455](https://github.com/lid-labs/hevc.js/pull/455) [`23d6381`](https://github.com/lid-labs/hevc.js/commit/23d6381477bafae83393d9958b1faf350b327e27) Thanks [@privaloops](https://github.com/privaloops)! - Try the H.264 encoder's `quality` latency mode before `realtime`. On an Apple M4 Pro, Chrome 159 and Safari 27.2 dropped frames silently in `realtime` at low bitrates, and never in `quality`, which encoded as fast or faster ([#442](https://github.com/lid-labs/hevc.js/issues/442)). `realtime` remains the fallback for a backend that refuses `quality`.

- [#458](https://github.com/lid-labs/hevc.js/pull/458) [`7dd795d`](https://github.com/lid-labs/hevc.js/commit/7dd795db6bd8fa6d84a68127e2144a6544868b7a) Thanks [@privaloops](https://github.com/privaloops)! - Reject PPS, SPS and slice header values outside the ranges H.265 sets for them. A malformed or crafted stream could make the decoder read or write outside its buffers (merge candidate list, tile scan tables, dequantisation tables); such parameter sets and slices are now rejected. Valid streams are unaffected (JCT-VC conformance 147/147).

- [#461](https://github.com/lid-labs/hevc.js/pull/461) [`a67a3f1`](https://github.com/lid-labs/hevc.js/commit/a67a3f12209f997d9b075d47b84a661fd85eb409) Thanks [@privaloops](https://github.com/privaloops)! - Put deadlines on WebCodecs awaits. The encoder's capability probes reject after 5 s with a `WebCodecsTimeoutError`, `checkSupport()` then returns `false`, and `H264Encoder.flush()` rejects once the encoder has returned no chunk for 10 s, so a stuck `VideoEncoder` fails the segment instead of freezing playback with no error ([#454](https://github.com/lid-labs/hevc.js/issues/454)). In the Shaka plugin, a failed transmux rejects with a `shaka.util.Error` (`TRANSMUXING_FAILED`), with the segment URI and the original error as data.

## 1.9.3

### Patch Changes

- [#429](https://github.com/lid-labs/hevc.js/pull/429) [`b2c60a0`](https://github.com/lid-labs/hevc.js/commit/b2c60a0ef1785be81c71affc32dd292a4059276c) Thanks [@privaloops](https://github.com/privaloops)! - Fix playback stalling after a seek in muxed audio+video HEVC renditions: each track of a muxed segment is now placed from its own `tfdt`.

## 1.9.2

### Patch Changes

- [#425](https://github.com/lid-labs/hevc.js/pull/425) [`adb3898`](https://github.com/lid-labs/hevc.js/commit/adb3898b3eb4dfb8d500bae795da07ba74a8b00c) Thanks [@privaloops](https://github.com/privaloops)! - Place segments made of several fragments (CMAF chunks) at their own decode time. Their `tfdt` was ignored, so after a seek the transcoded media was appended at the end of the buffer and playback did not resume.

## 1.9.1

### Patch Changes

- [#416](https://github.com/lid-labs/hevc.js/pull/416) [`0636d02`](https://github.com/lid-labs/hevc.js/commit/0636d024365c4b8994962a15ebbd2cd49c6026b4) Thanks [@privaloops](https://github.com/privaloops)! - Package metadata: the `author` field now names the publisher, Lion informatique et Développement (LID). No code change.

## 1.9.0

### Minor Changes

- [#407](https://github.com/lid-labs/hevc.js/pull/407) [`3bdec74`](https://github.com/lid-labs/hevc.js/commit/3bdec74f1e1b0d7fede9ed1d9a95a08ee76813bd) Thanks [@privaloops](https://github.com/privaloops)! - See through an asynchronous `latencyMode` refusal.
  
  Gecko answers `true` to `isConfigSupported()`, takes `configure()` without throwing, and then
  closes the encoder through its error callback with `EncodingError: The given encoding is not
  supported.` Every check was synchronous, so the constructor kept `realtime`, the encoder died a
  few milliseconds later, and the failure surfaced from a browser task where no `catch` could
  reach it: no fallback, no chunk, no diagnosable error.
  
  `H264Encoder.validateLatencyModes()` configures a real encoder and flushes it empty, which
  settles the question without encoding a frame, and memoises the verdict for the realm.
  `checkSupport()` goes through it, the error callback records instead of throwing, and `flush()`
  rejects naming the mode and the cause.

## 1.8.0

### Minor Changes

- [#398](https://github.com/lid-labs/hevc.js/pull/398) [`bba18b1`](https://github.com/lid-labs/hevc.js/commit/bba18b1b1eb24946b261d7eb9cb4167afa3703fc) Thanks [@privaloops](https://github.com/privaloops)! - H264Encoder: probe the configuration that gets used, and fall back from `realtime` to `quality`
  
  `checkSupport()` probed a different configuration from the one the constructor
  applies — fixed codec against a resolution-derived one, 640×480 against the real
  size, `prefer-software` against `no-preference`, and no `latencyMode` or `avc` at
  all. On a backend that encodes H.264 in `quality` but not in `realtime`, the probe
  answered yes and `configure()` then threw on the first segment. Both plugins gate
  their whole MSE intercept on that probe, so they promised transcoding and failed
  once a segment arrived.
  
  Both paths now build the same config through one function, and the constructor
  tries `realtime` then `quality` before giving up, rather than throwing on the
  first refusal; the two configs differ by `latencyMode` alone. `checkSupport()`
  takes optional dimensions, since the codec string depends on resolution;
  without them it probes 720p, which is what callers that have not seen a
  segment yet can do.
  
  No user-agent test. Measured on an Apple M4 Pro / macOS 26.6, Firefox 155 and
  Zen (Gecko 159) both accept `realtime` at 720p, 1080p and 4K, while [#380](https://github.com/lid-labs/hevc.js/issues/380)
  reports a refusal on Zen under macOS too — so the refusal was not reproduced,
  and what flips it is not established. Nothing measured supports a user-agent
  test either: the Zen measured here reports `Firefox/159.0`, a string that does
  not name Zen, and accepts, as Firefox 155 does.
  
  Bumped minor rather than patch: `checkSupport()` gains an optional parameter and
  the class a `latencyMode` getter, which is a compatible addition to a publicly
  exported class.

## 1.7.0

### Minor Changes

- [#372](https://github.com/lid-labs/hevc.js/pull/372) [`16fff82`](https://github.com/lid-labs/hevc.js/commit/16fff829fc4e0155afdbd10346eff7f8ca349da8) Thanks [@privaloops](https://github.com/privaloops)! - Transcode several segments at once. `installMSEIntercept({ poolSize })` keeps up
  to `poolSize` transcode workers, each with its own WASM decoder, so segments
  transcode in parallel while the SourceBuffer is still fed in segment order.
  Default: 2 from four hardware threads up, 1 below; `poolSize: 1` is the previous
  behaviour, one segment at a time.
  
  Measured in Chromium through Playwright on an Apple M4 Pro, 2026-10-30, on the
  30s ABR DASH preset with transcoding forced: time to buffer 28s of media, three
  alternated rounds, 10.6s with one worker against 8.1s with two — 1.31x. The
  whole pipeline does not scale with the pool, since demuxing, the appends and the
  player's own work stay on one thread and the WebCodecs encode was already
  asynchronous.
  
  A segment goes to a second worker only when it starts on an IDR or a BLA
  picture, which resets the decoder by type. A CRA-led (open GOP) segment stays on
  the worker that decoded its predecessor: its RASL pictures reference that
  predecessor, which is in that worker's DPB and in no other, so another worker
  would decode them against unrelated pictures — wrong frames rather than an
  error. Where a stream is segmented that way, the pool therefore has no effect
  rather than a wrong one.
  
  Fixes found while building it:
  
  - Nothing is dispatched while an init segment is being parsed. `initParsed` only
    flips when the parse finishes, so on a re-sent init — an ABR switch — the
    dispatch could hand a media segment to a transcoder in the middle of parsing
    other parameter sets; on the main-thread path that is a reentrant call on the
    one instance parsing them.
  - `TranscodeWorkerClient.processInitSegment()` waits for the init segment it was
    given. It returned the promise a previous init had already resolved, so a
    re-sent init came back before the worker had seen the message, and a caller
    that awaited it was told the new parameter sets were parsed when they were not.
  
  - `TranscodeWorkerClient.abort()` no longer restarts its segment id count. The
    worker can still be inside a streaming segment when the abort reaches it, and
    a late `streamingDone` from the abandoned segment matched the handler of a new
    segment that had been given the same id, resolving it before its data had
    arrived. Ids stay monotonic, so a late message matches nothing.
  - `@hevcjs/dashjs-plugin` forwards `logLevel` and `poolSize` to the intercept.
    `logLevel` was accepted and dropped before, so the documented option did
    nothing on that plugin.

### Patch Changes

- [#369](https://github.com/lid-labs/hevc.js/pull/369) [`aeaca00`](https://github.com/lid-labs/hevc.js/commit/aeaca00476718082cbc1c015255b771f1bfd1db9) Thanks [@privaloops](https://github.com/privaloops)! - Faster decoding: a picture whose luma and chroma are both 8 bits is now stored
  one byte per sample instead of two, so motion compensation, the loop filters and
  the SAO backup copy move half the bytes. With it come an int16-lane default
  weighted prediction for 8-bit pictures, a `derive_bs` shortcut when both sides of
  an edge carry the same motion, vectorised motion-compensation copies, one
  deblocking instance per edge direction and lane-shuffled transform transposes.
  
  On one thread on an Apple M4 Pro, 2026-10-30: 6-18% fewer instructions retired
  and 11-25% fewer cycles across the four reference streams; 135 → 145 fps on
  `bbb1080_50f.265`, 29.7 → 32.5 fps on `bbb4k_25f.265` and 39.5 → 45.2 fps on
  `bbb4k_singleslice.265` under Node 24.4.1. Decoded output is unchanged: the 147
  streams of the JCT-VC HEVC v1 conformance suite still match their reference MD5,
  and the WASM build decodes the 50-stream set exactly like the native one.
  
  The WASM binary grows from 290 418 to 336 019 bytes (116 139 with `gzip -9`),
  the price of the two sample-type instances of each templated kernel; Main 10
  keeps its 16-bit path. `HEVCFrame` gains `bytes_per_sample` in the C struct, and
  the JS side widens an 8-bit plane into the `Uint16Array` planes it already
  returned, so the JavaScript API is unchanged.

- [#374](https://github.com/lid-labs/hevc.js/pull/374) [`4019420`](https://github.com/lid-labs/hevc.js/commit/40194201645bc3124be980b4294fc60855902953) Thanks [@privaloops](https://github.com/privaloops)! - Faster CABAC: a context variable is one byte. §9.3.2.2 keeps `pStateIdx` and
  `valMps` apart, and the decoder held them in two bytes; they are now the
  combined state `pStateIdx << 1 | valMps`, as ffmpeg does. That is one load and
  one store per bin instead of two, and the `valMps` swap §9.3.4.3.2 prescribes at
  `pStateIdx` 0 comes out of the LPS transition table rather than a branch and a
  second store. The three state-indexed tables are built at compile time from
  Tables 9-48 to 9-50, which stay the single source of truth.
  
  Measured on one thread on an Apple M4 Pro, 2026-10-30, two binaries alternated
  over three rounds, minimum of each: instructions retired 46.411 → 45.763G on
  `bbb4k_25f.265` (−1.40%), where the residual coding is about 29% of cycles, and
  25.380 → 25.180G on `bbb1080_50f.265` (−0.79%); cycles 5.408 → 5.300G on the
  latter, while the 4K cycle reading moved within its noise. Decoded output is
  unchanged: 147/147 conformance streams, the 50-stream WASM/native diff, and the
  219 unit tests.
  
  The WASM binary grows from 336 019 to 343 610 bytes (117 830 with `gzip -9`),
  768 of which are the new tables; the docs restate it as 336 KB, ~115 KB
  gzip-compressed.

- [#374](https://github.com/lid-labs/hevc.js/pull/374) [`f26d42f`](https://github.com/lid-labs/hevc.js/commit/f26d42f0ff33a7df53c4299e758cf28d8583f1ff) Thanks [@privaloops](https://github.com/privaloops)! - Deblocking skips runs of empty edge positions a word at a time. A 1080p picture
  offers about 130k four-sample segment positions and only 44k of them carry an
  edge, and the flag grid holds one byte per 4x4 block while the filter walks the
  8x8 grid, so one 64-bit read answers "is any of the next eight columns worth
  visiting" — masked to the even bytes for a vertical edge, since the odd ones mark
  4-pixel-aligned transform boundaries §8.7.2 does not filter.
  
  Measured on one thread on an Apple M4 Pro, 2026-10-30, instructions retired, two
  binaries alternated over three rounds: −0.23% on `bbb1080_50f.265`, −0.19% on
  `demo/bbb1080_singleslice.265`, −0.25% on `bbb4k_25f.265` and −0.67% on
  `demo/bbb4k_singleslice.265`, which is where deblocking weighs most. Decoded
  output is unchanged: 147/147 conformance streams and the 50-stream WASM/native
  diff.

- [#379](https://github.com/lid-labs/hevc.js/pull/379) [`aa43064`](https://github.com/lid-labs/hevc.js/commit/aa430646d070fec3cdea4cc4884003c3b3548b83) Thanks [@privaloops](https://github.com/privaloops)! - The WASM module reports where the fields of its `HEVCFrame` struct sit, through a
  new `hevc_frame_layout()` export, and the readers that walk a frame in its memory
  ask for it instead of carrying their own copy of the offsets.
  
  Five readers did: this package's `decoder.ts` and `worker.ts`, and the unbundled
  `src/wasm/hevc_decoder.js`, `src/wasm/worker.js` and `tools/wasm_decode.cjs`. Only
  the first two can share a module — the others load as a script, a worker and a
  CommonJS tool — so the offsets were duplicated by construction, and what kept
  them honest was a compile-time `offsetof` guard naming the five files. The guard
  is gone with the duplication it guarded: a reader now follows the binary it is
  actually talking to.
  
  What each reader still names is the **field names**, and a name the module does
  not report throws rather than reading `undefined` as an offset. A unit test
  fabricates a layout with every field moved and the struct grown, and fails
  against hardcoded offsets.
  
  `flush()` allocated 52 bytes for the struct where the other paths asked the
  layout for its size; it asks too now. A field added to `HEVCFrame` would
  otherwise have had the module write past that allocation.
  
  No behaviour change for a caller of `@hevcjs/core`.

- [#376](https://github.com/lid-labs/hevc.js/pull/376) [`0bc5147`](https://github.com/lid-labs/hevc.js/commit/0bc5147f114d798e802d0355907cda3697b2f630) Thanks [@privaloops](https://github.com/privaloops)! - The filter grids are filled a row at a time. `decode_coding_unit` and the
  transform tree wrote `log2_tu_size_grid`, `cbf_luma_grid` and the edge flags one
  4x4 block at a time, deriving each index with `(x0 + dx) / 4` — a signed division
  the compiler has to spell out, since it cannot know the operand is non-negative.
  A CU or TU row is contiguous in those grids, so it is one store of up to 8 bytes,
  and the coordinates become shifts.
  
  Rows are filled with `memcpy` of a constant size rather than `memset`: for a size
  the compiler cannot see, the WASM build emits a call, and a 2- or 4-byte call per
  row costs more than the loop it replaces. Measured — the `memset` version came out
  at −0.86% to −2.47% of native instructions but −0.27% to +0.68% in WASM, while the
  version shipped here gains on both.
  
  Measured on one thread on an Apple M4 Pro, 2026-10-30, two binaries alternated,
  min of 3 rounds. Native, instructions retired (`hevc-bench -n 5` under
  `/usr/bin/time -l`): −1.60% on `bbb1080_50f.265`, −2.34% on
  `demo/bbb1080_singleslice.265`, −1.41% on `bbb4k_25f.265`, −2.20% on
  `demo/bbb4k_singleslice.265`. WASM, instructions retired of the `node` process
  running `tools/bench_wasm.cjs`: −0.89%, −0.70% and −0.64% on the first three.
  Native cycles land between −0.89% and +0.67%, which is flat: the machine was
  loaded, where cycles move by several percent between rounds and only instruction
  counts are stable.
  
  Decoded output is unchanged: 147/147 conformance streams, the 51-stream
  WASM/native diff and 220 ctest. The WASM binary grows from 343 601 to 344 571
  bytes: `fill_grid_row` spells out four store widths where the loops it replaces
  were one.

- [#378](https://github.com/lid-labs/hevc.js/pull/378) [`ed384b8`](https://github.com/lid-labs/hevc.js/commit/ed384b8186195310b43820384b22007b4f685279) Thanks [@privaloops](https://github.com/privaloops)! - Building the intra reference samples got two cheaper steps.
  
  The samples were read one at a time through `Picture::get()`, which tests the
  picture's sample width on every one of them. Availability is already decided per
  4x4 block, so the reads run in runs along a row of the top edge or a column of
  the left edge: the width is now resolved once per run, and the row case
  vectorises.
  
  The Z-scan address §6.4.1 compares for same-CTB availability was an eight-step
  bit-interleave loop, run once per 4x4 block tested. It is now one lookup per
  coordinate in a 256-entry spread table built at compile time.
  
  Measured on one thread on an Apple M4 Pro, 2026-10-30, two binaries alternated,
  min of 3 rounds. Native instructions retired (`hevc-bench -n 5` under
  `/usr/bin/time -l`): −1.59% on `bbb4k_25f.265`, −1.66% on `bbb1080_50f.265`,
  −2.48% on `full_qcif_10f.265`, which is all-intra. WASM, instructions retired of
  the `node` process running `tools/bench_wasm.cjs`: −0.87% and −0.69%. Cycles
  land between −1.34% and +0.24%, i.e. flat on a loaded machine.
  
  Decoded output is unchanged: 147/147 conformance streams, the 51-stream
  WASM/native diff and 220 ctest.

- [#377](https://github.com/lid-labs/hevc.js/pull/377) [`eb2a753`](https://github.com/lid-labs/hevc.js/commit/eb2a753d0695a42142ac808631dbc99bd0a93c2b) Thanks [@privaloops](https://github.com/privaloops)! - Each decoded picture keeps its motion field for TMVP on a 16x16 grid instead of a
  4x4 one. §8.5.3.2.9 masks the collocated position down to a 16x16 grid before
  reading it, so fifteen sixteenths of the copy every picture carried were entries
  no reader could reach.
  
  What this buys is mostly memory, which matters more for the WASM build than the
  instruction count does: peak resident size over a decode drops 22% at 4K (551 to
  429 MiB) and 15% at 1080p (287 to 244 MiB), because every picture the DPB holds
  carries 5.8 MB less at 4K.
  
  Measured on one thread on an Apple M4 Pro, 2026-10-30, two binaries alternated,
  min of 3 rounds, `hevc-bench -n 5` under `/usr/bin/time -l`. Native: instructions
  retired −0.39% on `bbb4k_25f.265` and −0.31% on `bbb1080_50f.265`, cycles −0.56%
  and −1.23%. WASM, instructions retired of the `node` process running
  `tools/bench_wasm.cjs`: −0.23% and −0.42%.
  
  Decoded output is unchanged: 147/147 conformance streams, the 51-stream
  WASM/native diff and 220 ctest.

## 1.6.0

### Minor Changes

- [#343](https://github.com/lid-labs/hevc.js/pull/343) [`87bb5a8`](https://github.com/lid-labs/hevc.js/commit/87bb5a82604d474b0cf20ecd0f3493e49e2424e9) Thanks [@privaloops](https://github.com/privaloops)! - `@hevcjs/core/decoder`: a decoder-only entry point (`HEVCDecoder` and its types) that does not pull mp4box into the app's bundle. `@hevcjs/mediabunny-plugin` imports from it, which brings an app bundle that only registers the plugin from 150 KB down to 8.4 KB minified.

### Patch Changes

- [#325](https://github.com/lid-labs/hevc.js/pull/325) [`e922213`](https://github.com/lid-labs/hevc.js/commit/e92221374d0061885d9c3c10480b5298b7d5364e) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: streams with constrained intra prediction decode correctly; intra prediction no longer reads the samples of inter coded units.

- [#297](https://github.com/lid-labs/hevc.js/pull/297) [`c847fed`](https://github.com/lid-labs/hevc.js/commit/c847fed4b36f4828f48b19c8b3b6151fb5858fcd) Thanks [@privaloops](https://github.com/privaloops)! - The deblocking filter reads the POCs of the reference picture lists once per picture instead of querying the DPB for every edge segment. Decoded output is unchanged, bit for bit. Measured with the WASM build under Node 24: under 1% less decode time at 1080p and 4K.

- [#323](https://github.com/lid-labs/hevc.js/pull/323) [`efd3868`](https://github.com/lid-labs/hevc.js/commit/efd386812320650d9265cea26fc114be6141e5bf) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: streams with dependent slice segments, alone or combined with WPP, decode correctly. They used to decode to wrong pictures, abort, or hang.

- [#290](https://github.com/lid-labs/hevc.js/pull/290) [`05fdae1`](https://github.com/lid-labs/hevc.js/commit/05fdae1a88ae37cdc0c1a212a9ccec96daef6e2e) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: an end-of-sequence NAL now opens a new coded video sequence at the next IRAP, as §8.1 requires. That IRAP's RASL pictures are no longer output, and the pictures of the previous sequence still pending output are dropped when `NoOutputOfPriorPicsFlag` is 1 — always after an EOS on a CRA, and on an IDR or BLA that sets `no_output_of_prior_pics_flag` — matching ffmpeg frame for frame. Dropped pictures are reported by `takeSuppressedPictures()`, so timestamps stay aligned. `cvsId` now also increments on a CRA that opens a sequence, so a stream starting on a CRA numbers its sequences from 1 instead of 0; ordering is unchanged.

- [#322](https://github.com/lid-labs/hevc.js/pull/322) [`9e46057`](https://github.com/lid-labs/hevc.js/commit/9e460573797de74c7798857c291827de94955c45) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: streams whose SPS carries HRD parameters in its VUI now decode correctly; they used to decode to garbage. A corrupt or desynchronised stream can no longer make the decoder loop forever while parsing coefficients or motion vector differences.

- [#328](https://github.com/lid-labs/hevc.js/pull/328) [`141b358`](https://github.com/lid-labs/hevc.js/commit/141b358dc6f2626376b862d8d9be5d9c7931edd8) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: streams with long-term reference pictures decode correctly with TMVP, and a PPS sent before the SPS it refers to is no longer rejected. With this, all 147 streams of the JCT-VC HEVC v1 conformance suite decode bit-exactly.

- [#306](https://github.com/lid-labs/hevc.js/pull/306) [`267b7ef`](https://github.com/lid-labs/hevc.js/commit/267b7ef421285312f607aa19b530bfb8d22aed0f) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: merge candidate pruning compares only the reference lists a candidate uses. Next to an 8x4 or 4x8 prediction unit whose bi-prediction had been turned into uni-prediction, a duplicate candidate was kept and later merge indices selected the wrong motion, corrupting B pictures. The JCT-VC scaling list conformance streams now decode bit-exactly.

- [#326](https://github.com/lid-labs/hevc.js/pull/326) [`c5820d7`](https://github.com/lid-labs/hevc.js/commit/c5820d79227df4c62cf4d62a04d677f8e1243c3a) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: streams with PCM coding units decode correctly — PCM samples on fewer bits than the bit depth, PCM samples starting on a byte boundary, and PCM units next to the loop filters all used to decode wrong.

- [#307](https://github.com/lid-labs/hevc.js/pull/307) [`8ebcfb1`](https://github.com/lid-labs/hevc.js/commit/8ebcfb1840cd3677e29def2f2d54312aa9cefd04) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: the reference picture lists and the collocated picture are built for each slice instead of once per picture from the first slice. Pictures whose slices use different lists, such as different numbers of active references or list modification, were predicted from the wrong reference pictures in every slice after the first.

- [#324](https://github.com/lid-labs/hevc.js/pull/324) [`2a60790`](https://github.com/lid-labs/hevc.js/commit/2a60790756335790d654305b71f67832803e9236) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: streams with a parallel merge level above 2 decode correctly. The bi-to-uni restriction of 8x4 and 4x8 prediction units was skipped in 8x8 coding units sharing a merge list, which corrupted B pictures.

- [#327](https://github.com/lid-labs/hevc.js/pull/327) [`4174a7e`](https://github.com/lid-labs/hevc.js/commit/4174a7eb9d845f2c36ce09b0732579b3f8a1e327) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: fixes three conformance defects. Pictures after a non-reference picture or a CRA with a nonzero POC could be output in the wrong order; an IDR or BLA with `no_output_of_prior_pics_flag` dropped pictures that should have been output; and streams whose minimum transform size is above 4x4 decoded to wrong pictures.

- [#296](https://github.com/lid-labs/hevc.js/pull/296) [`aa242a8`](https://github.com/lid-labs/hevc.js/commit/aa242a814001274559e6bbab0256ff3695d97b40) Thanks [@privaloops](https://github.com/privaloops)! - Faster coefficient parsing in the WASM decoder: `residual_coding` now derives the `sig_coeff_flag` context once per sub-block, reads coefficient levels over the significant positions only, and locates the last significant coefficient directly. Decoded output is unchanged, bit for bit. Measured with the WASM build under Node 24: about 6% less decode time at 1080p and 8–9% at 4K.

- [#303](https://github.com/lid-labs/hevc.js/pull/303) [`58e4e5d`](https://github.com/lid-labs/hevc.js/commit/58e4e5dad6a19c2239ec12e790dfac6ac1c39ae0) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: an SPS or PPS whose scaling list data is out of the ranges of §7.4.5 is now rejected. A malformed `scaling_list_pred_matrix_id_delta` could make the decoder read past its scaling list tables. Conforming streams decode as before.

- [#332](https://github.com/lid-labs/hevc.js/pull/332) [`c8100e6`](https://github.com/lid-labs/hevc.js/commit/c8100e6ff39b963dd4a04bfb1b9763397131b6d1) Thanks [@privaloops](https://github.com/privaloops)! - Faster WASM decoding: SIMD inter-prediction interpolation, inverse transforms, SAO and deblocking, transforms and dequantization bounded to the nonzero coefficients, and a faster CABAC engine. Measured under Node 24 on an Apple M4 Pro: 91 to 135 fps on a 1080p stream, 23.8 to 29.7 and 30.8 to 40 fps on two 4K streams. Decoded output is unchanged, bit for bit.

- [#311](https://github.com/lid-labs/hevc.js/pull/311) [`770eb45`](https://github.com/lid-labs/hevc.js/commit/770eb45440252a0a6c0db6d7ccc3a61054522d6c) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: streams with tiles decode correctly. Each tile now starts at its entry point with freshly initialised CABAC contexts; before, a tiled stream could decode to wrong pictures from one tile on, or abort.

- [#301](https://github.com/lid-labs/hevc.js/pull/301) [`d3a0ebf`](https://github.com/lid-labs/hevc.js/commit/d3a0ebf60c2b8b742ff64502dd415cfa5e07a7a3) Thanks [@privaloops](https://github.com/privaloops)! - Fix decoding of streams that use transform skip or scaling lists sent in the bitstream: transform-skip residuals were scaled 4 times too small, and explicit scaling list coefficients were applied at the wrong positions. Streams using neither tool decode exactly as before.

- [#330](https://github.com/lid-labs/hevc.js/pull/330) [`5b23efa`](https://github.com/lid-labs/hevc.js/commit/5b23efafd382c54126e8c823d2c63f9fecf0803d) Thanks [@privaloops](https://github.com/privaloops)! - Decoder: about 5% faster at 1080p and 9% at 4K in WebAssembly, by no longer zeroing large scratch buffers for every transform unit. Output is unchanged.

## 1.5.0

### Minor Changes

- [#286](https://github.com/lid-labs/hevc.js/pull/286) [`43d1e25`](https://github.com/lid-labs/hevc.js/commit/43d1e25526afea7690020ffe3bf088db597da48b) Thanks [@privaloops](https://github.com/privaloops)! - Compute-aware decider: new `reason: "floor"` when decoding runs below real time but the player is already on the lowest variant, so there is nothing to cap to. It used to report `hold`, which looked the same as a feedback loop that never reacted. No cap is applied on `floor`. Code that switches exhaustively on `reason` needs a case for it; the plugins' `onObservation` now takes the core's `ComputeAwareDecision["reason"]` type.

## 1.4.9

### Patch Changes

- [#281](https://github.com/lid-labs/hevc.js/pull/281) [`cbe7dd2`](https://github.com/lid-labs/hevc.js/commit/cbe7dd26fe462bdfa17234ef1f0df2a14d23035e) Thanks [@privaloops](https://github.com/privaloops)! - Published through npm trusted publishing (OIDC) instead of a stored token, so each release now carries an npm provenance attestation linking it to the GitHub Actions run that built it. No code change.

## 1.4.8

### Patch Changes

- [#278](https://github.com/lid-labs/hevc.js/pull/278) [`1efc4c6`](https://github.com/lid-labs/hevc.js/commit/1efc4c60535fc15647a6158397ff0c6836226d49) Thanks [@privaloops](https://github.com/privaloops)! - Treat the first IRAP that opens decoding as starting a coded video sequence (§8.1).

  A decoder handed a segment that opens before its IRAP — what a seek to a segment not aligned on one produces — reached that IRAP with the "first picture" flag already spent on a picture that preceded it. The IRAP took `NoRaslOutputFlag = 0`, so its RASL set was output although nothing before it had been decoded.

  Measured on an open-GOP stream cut at its first RASL picture: 4 frames out, pixel-identical to ffmpeg, against 7 before this change and 10 before the §8.1 override shipped in 1.4.7.

  Aligned segments are unaffected: a stream opening on an IRAP already took this path.

## 1.4.7

### Patch Changes

- [#274](https://github.com/lid-labs/hevc.js/pull/274) [`6489a92`](https://github.com/lid-labs/hevc.js/commit/6489a929b583ddd73e2af4a50f9603f1c6f3d411) Thanks [@privaloops](https://github.com/privaloops)! - Do not output RASL pictures that cannot be reconstructed (§8.1).

  §8.1 ends the derivation of `PicOutputFlag` with an override the decoder never applied: a RASL picture whose associated IRAP has `NoRaslOutputFlag = 1` is set to 0. Such a picture references pictures preceding that IRAP in decode order, which were never decoded — it was being decoded against whatever the DPB held, concealed to neutral grey by the missing-reference path, and muxed like any other frame.

  The transcoder starts a decoder mid-stream on every segment, so a segment opening on a CRA with RASL pictures — a plain open GOP — hit this at startup and after every seek. Measured on the new fixture, which opens on its CRA: 7 frames out where ffmpeg outputs 4.

  A RASL picture decoded before any IRAP is suppressed too: with no IRAP decoded there are no references at all. This is what a segment not aligned on an IRAP produces.

  Open-GOP streams therefore emit fewer frames per segment than before. The timestamps follow: each suppressed picture is reported as `(cvs_id, poc)` and consumes its display slot, the machinery already in place for `pic_output_flag`, so the muxed segment starts on the first frame actually output instead of three frames early.

## 1.4.6

### Patch Changes

- [#261](https://github.com/lid-labs/hevc.js/pull/261) [`f768c61`](https://github.com/lid-labs/hevc.js/commit/f768c6158c0764ab91b313b43594ad5943340872) Thanks [@privaloops](https://github.com/privaloops)! - Honour `pic_output_flag`: a picture the bitstream marks as not for output is decoded, may serve as a reference, and is no longer emitted. The decoder reports each suppressed picture as `(cvs_id, poc)`, and the segment transcoder uses it to skip that sample's timestamp instead of shifting every later frame of the segment onto the wrong one. `HEVCFrame` gains `cvsId`, since POC restarts at every IRAP and alone cannot order pictures across one.

- [#271](https://github.com/lid-labs/hevc.js/pull/271) [`b3e5fd7`](https://github.com/lid-labs/hevc.js/commit/b3e5fd73b0bf9d3dff24140a4a6bc21961f57ab5) Thanks [@privaloops](https://github.com/privaloops)! - Build the reference lists on intra slices too (`decoder.cpp`).

  `construct_ref_pic_lists` was called only for P and B slices, although it handles an I slice by clearing the lists and returning. The lists are read unconditionally right after decoding — each picture's reference POCs are stored for TMVP scaling — so on an IRAP they were read as the previous picture had left them, while that IRAP had just unmarked every reference of the sequence ending and `alloc_picture()` had evicted them. AddressSanitizer reports a heap-use-after-free on the first picture of the second sequence.

  Reachable when inter pictures precede the IRAP of a second sequence — a segment spanning a mid-stream IDR.

- [#262](https://github.com/lid-labs/hevc.js/pull/262) [`1650d55`](https://github.com/lid-labs/hevc.js/commit/1650d557b9e755e3c2f4195fb2d9438237a331e2) Thanks [@privaloops](https://github.com/privaloops)! - Re-create the H.264 encoder when an ABR switch changes the source resolution on the MSE-intercept path (dash.js, hls.js).

  `processInitSegment` overwrote `_width`/`_height` with the new variant's dimensions while the encoder configured for the previous one kept running. The dimension check in `_prepareEncoder` then compared incoming frames against the freshly written dimensions, found no change, and never rebuilt the encoder — so after an up-switch the picture stayed at the lower rendition for the rest of the stream while the player reported the higher one. Measured on the ABR demo preset: switch to 1080p at t≈2s, `videoHeight` still 480 at t=30s. `prepareInit`, the Shaka path, already reset itself, which is why Shaka was unaffected.

  The parameter sets extracted from a new init segment are also re-armed, so the new stream's VPS/SPS/PPS reach the decoder instead of being dropped as already fed.

- [#271](https://github.com/lid-labs/hevc.js/pull/271) [`b3e5fd7`](https://github.com/lid-labs/hevc.js/commit/b3e5fd73b0bf9d3dff24140a4a6bc21961f57ab5) Thanks [@privaloops](https://github.com/privaloops)! - Frame durations around a picture suppressed by `pic_output_flag`.

  - When the suppressed picture was a segment's last, the frame before it kept its own slot's duration and the muxed segment came up a frame short, while the next segment's `tfdt` still starts a full segment later — so the timeline gained a hole at that join. Both transcoder paths now close the last frame on the end of the segment, one slot past the last sample. A frame extrapolated past the sample list has no successor and keeps its nominal duration.
  - On the streaming path, the last frame of a full batch fell back to its slot's nominal duration because the frame after it was not decoded yet, so a picture suppressed exactly on a batch boundary (slot 30, 60, …) left that frame a slot short. A batch is now held back until one frame past it is available, which costs one frame of latency and keeps the memory bound.
  - `TranscodePipeline` times frames off its own clock rather than off the sample PTS, so a suppressed picture costs it nothing to re-map — but the list the decoder keeps for callers that do is only emptied by reading it, and this one never read it. It now drains it.

## 1.4.5

### Patch Changes

- [#256](https://github.com/lid-labs/hevc.js/pull/256) [`a7b91aa`](https://github.com/lid-labs/hevc.js/commit/a7b91aac413102c7d8843d95df4629bffc3f4442) Thanks [@privaloops](https://github.com/privaloops)! - Fix two reference-picture defects that survive a mid-stream start, which is how
  the segment transcoder always begins.

  `perform_inter_prediction` read its prediction buffers whether or not a reference picture
  existed: a null entry in a reference list left `predFlagLX` set, and weighted
  prediction then read all samples of an 8 KB stack buffer nothing had written.
  Output was undefined and varied between runs. Missing references now clear the
  flag, and a PU with no reference at all is concealed with neutral grey instead
  of reaching the bi-prediction branch with two untouched buffers.

  Long-term references signalled through the SPS were dropped: the slice header
  parser left `PocLsbLt` and `UsedByCurrPicLt` at zero for the `num_long_term_sps`
  entries whose values §7.4.7.1 derives from the SPS tables, while the DPB read
  those same arrays for every index. Such a reference landed in `PocLtFoll`,
  never reached the reference lists, and made the parser's `NumPicTotalCurr`
  disagree with the DPB's.

  Also rejects `chroma_format_idc` 2 and 3 at SPS parse. Neither was supported —
  the inter chroma buffers are sized for 4:2:0 and would have been overrun by
  either — and nothing else in the decoder turned them away.

  Two adjacent defects the above made reachable: `DeltaPocMsbCycleLt` is now
  accumulated across each run of long-term entries per §7.4.7.1 instead of read as
  the raw syntax element, and `DPB::ref_pic_list0/1` reject a negative index
  rather than reading one element before the vector.

## 1.4.4

### Patch Changes

- [#251](https://github.com/lid-labs/hevc.js/pull/251) [`486261b`](https://github.com/lid-labs/hevc.js/commit/486261b042d0acfc758651fa3bcea4c171ebec12) Thanks [@privaloops](https://github.com/privaloops)! - Reject the two §8.3.4 bitstream conformance violations that reference list
  construction never checked. A P/B slice with `NumPicTotalCurr == 0` sent the
  decoder into a non-terminating loop — no allocation, no exception, so the
  transcode worker simply stopped producing frames — and an out-of-range
  `list_entry_lX` read a reference picture pointer past the end of the list.

## 1.4.3

### Patch Changes

- [#240](https://github.com/lid-labs/hevc.js/pull/240) [`dc16558`](https://github.com/lid-labs/hevc.js/commit/dc165583d967a700de6574b64b9221186dcc86f6) Thanks [@privaloops](https://github.com/privaloops)! - Bound decoder memory during a transcode, and fix the §C.5.2.2 bumping conditions it relies on.

  Both transcoder paths now drain the decoder after every feed instead of feeding a whole segment and draining once. Deferring the drain retained one DPB picture per frame — about 24 MB each at 4K, which overran the 2 GB WASM ceiling on a 2s segment. Memory is now bounded by the DPB itself, not by segment length. `processMediaSegmentStreaming` additionally ships each full batch as it is encoded, so the JS heap stays bounded too.

  Draining per picture put `DPB::drain` on the hot path, which exposed two defects in its §C.5.2.2 conditions: they included the current picture (the process runs before it is stored), and DPB fullness counted every stored picture rather than the occupied storage buffers, so the condition could never clear and drained the whole DPB in decode order. On streams with B-frames this emitted pictures out of display order. Both are fixed and pinned against the batched path on the B-frame fixtures.

## 1.4.2

### Patch Changes

- [#227](https://github.com/lid-labs/hevc.js/pull/227) [`cd71bce`](https://github.com/lid-labs/hevc.js/commit/cd71bceb80e2458bb57b516348db1422785d2745) Thanks [@privaloops](https://github.com/privaloops)! - Dequantize in 32-bit arithmetic on the common path.

  `perform_dequant` computed every coefficient through `int64_t`, which costs
  noticeably more than 32-bit arithmetic in WebAssembly. It was the second hottest
  function in a WASM profile of 1080p decoding, at 8% of samples.

  The width is only needed for the `<< qpPer` step: `coeff * m * scale` always fits
  in `int32` (at worst 32768 _ 255 _ 72, about 6.0e8). Dividing numerator and
  denominator by 2^qpPer rewrites

      ((X << qpPer) + (1 << (bdShift-1))) >> bdShift

  as `(X + (1 << (s-1))) >> s` with `s = bdShift - qpPer`, which stays in 32 bits.
  `s == 0` degenerates to `X`. When `qpPer > bdShift` — reachable, since `bdShift`
  is as low as 5 for 4x4 at 8-bit while `qpPer` reaches 8 — the original 64-bit
  path still runs.

  Output is byte-identical: the full suite (146 tests, oracle MD5 comparisons
  included) passes, and a build comparing the folded result against the reference
  formula for every coefficient reports no divergence across all fixtures and the
  1080p and 4K streams in full.

  Measured in WASM (emcc 6.0.8, single-threaded, A/B interleaved with the order
  swapped each round to cancel thermal drift): 1080p averages 82.9 -> 86.3 fps,
  about 4%, winning all six rounds.

- [#229](https://github.com/lid-labs/hevc.js/pull/229) [`e30e3e7`](https://github.com/lid-labs/hevc.js/commit/e30e3e79c3c5511f1aa47ec7d7a5299ab2a3e58d) Thanks [@privaloops](https://github.com/privaloops)! - Ship a WASM binary that is actually built from the current sources.

  The published package carries `wasm/hevc-decode.wasm`, a file committed to the
  repository. Nothing kept it in sync: `release.yml` only ran `pnpm build:js`, and
  `build:wasm` copied its output to `packages/core/dist/wasm/` — a directory that
  `tsup` then wiped (`clean: true`) and repopulated from the stale committed copy.
  So even a full `pnpm build` could not update it.

  The binary in 1.4.1 was built in April. Every release since then shipped it,
  including the decoder optimizations announced in 1.4.1 changelogs, none of which
  were in the published artifact.

  Fixed at both ends: `build:wasm` now writes to `packages/core/wasm/`, the source
  of truth, and `release.yml` builds the WASM before publishing.

  The toolchain also moved from emsdk 3.1.51 (late 2023) to 6.0.8, across every
  workflow. Measured on 1080p, A/B with the order swapped each round:

  - 3.1.51: 79.4 / 79.1 / 73.8 / 78.5 fps, 286,695 bytes
  - 6.0.8: 87.1 / 86.1 / 85.8 / 86.0 fps, 267,136 bytes

  That is about 9% faster and 7% smaller with no source change, and the ranges do
  not overlap. 3.1.51 also rejected `HEAPU16` in `EXPORTED_RUNTIME_METHODS`, an
  export the code relies on; 6.0.8 accepts it without warning.

  Verified with 28 end-to-end browser tests (hls.js, dash.js, Shaka, core, native
  playback and bugfix validation), the 146-test C++ suite and the JS unit tests.

  Documented binary size corrected from 236KB to 261KB across the READMEs and the
  site — the previous figure had not matched any shipped build for some time.

- [#230](https://github.com/lid-labs/hevc.js/pull/230) [`9605ca0`](https://github.com/lid-labs/hevc.js/commit/9605ca0795828ba65e8d017bb82f81492c020dc3) Thanks [@privaloops](https://github.com/privaloops)! - Fix two SAO fast-path gates and bound the band-offset table index.

  Follow-ups from a review of the SAO work landed earlier this week.

  **Band offset was gated on neighbourhood uniformity, which does not apply to
  it.** Edge offset reads two neighbours, so it genuinely needs the cross-slice /
  cross-tile check to be provably unnecessary. Band offset (§8.7.3.3) reads no
  neighbour at all, so no such check can ever fire — gating it on `ctbUniform`
  dropped every multi-slice and multi-tile stream onto the slow loop for nothing.
  The two paths now have their own gates.

  **`ctbHasPcmOrBypass` was recomputed once per component.** It scans the CU grid
  on luma coordinates, so all three components get the same answer; it is now
  computed once per CTB, next to the uniformity check it should have accompanied.
  Unexpectedly measurable on the benchmark stream — the guard was being evaluated
  three times per CTB rather than once.

  **The band-offset table was indexed without a bound.** `bandOffs[sample >>
bandShift]` trusted `sample <= maxVal`; the slow loop it replaced was
  structurally immune thanks to its `bandIdx < 4` test. Masking with `& 31` is a
  no-op while the invariant holds and keeps a corrupt plane or an inconsistent
  chroma bit depth from reading past a stack array.

  Output is byte-identical: 146/146 including the oracle MD5 comparisons.

  Measured in WASM (emcc 6.0.8, A/B with the order swapped each round), 1080p:
  78.7 / 81.0 / 81.6 before, 84.5 / 84.5 / 84.4 after.

## 1.4.1

### Patch Changes

- [#222](https://github.com/lid-labs/hevc.js/pull/222) [`24dc3bd`](https://github.com/lid-labs/hevc.js/commit/24dc3bde1e741ceefe11b8695a9ebcaaa1e68ce8) Thanks [@privaloops](https://github.com/privaloops)! - Speed up the SAO in-loop filter in the WASM decoder.

  `apply_sao` ran the cross-slice / cross-tile boundary test for every sample of
  every picture: the guard gating it (`ctx.slice_idx != nullptr`) was always true,
  because the decoder assigns that pointer unconditionally. The test can only
  change the outcome on a one-pixel CTB border, yet every sample paid four integer
  divisions plus the slice-header lookups.

  The neighbourhood is now checked once per CTB. When it is uniform (single slice,
  no tiles, or an interior CTB) and the CTB has no PCM / transquant-bypass CU, the
  edge- and band-offset loops run with no divisions, no per-sample bounds tests and
  no branch on the offset value. Otherwise the original path runs unchanged.

  Decoded output is byte-identical — the full suite (146 tests, including the
  pixel-perfect oracle MD5 comparisons) passes, and a build with bounds assertions
  enabled reports no out-of-range access.

  Measured in WASM (emcc 6.0.8, single-threaded, best of 3 x 3 runs):

  - 1080p, SAO on: 67.0 → 79.7 fps (1.19x)
  - 4K, SAO on: 18.5 → 21.5 fps (1.16x)
  - 1080p, SAO off: unchanged, as expected — the filter does no work on those
    streams, so this optimization does nothing for them

- [#223](https://github.com/lid-labs/hevc.js/pull/223) [`792b489`](https://github.com/lid-labs/hevc.js/commit/792b48949a916434bdeb6755a2f254ed4961a820) Thanks [@privaloops](https://github.com/privaloops)! - Index the CU / intra-mode / CTB grids with shifts instead of integer divisions.

  `cu_at`, `intra_mode_at`, `chroma_mode_at` and the deblocking boundary
  derivations divided sample coordinates by a power-of-two grid size whose value
  is only known at run time, so the compiler could not turn the division into a
  shift. These accessors sit on the hottest paths of the decoder, and WebAssembly
  has no cheap `i32.div_s`.

  All the coordinates involved are non-negative — picture-boundary edges return
  earlier, and the two decremented call sites are guarded — which makes the shift
  exactly equivalent. That precondition is now asserted in the accessors: it costs
  nothing in release builds, and a negative coordinate would otherwise turn a
  harmless truncation into an out-of-bounds index.

  Decoded output is byte-identical: the full suite (146 tests, oracle MD5
  comparisons included) passes, in a release build and in a build with assertions
  enabled.

  Measured in WASM (emcc 6.0.8, single-threaded, best of 3 x 3 runs):

  - 1080p: 79.7 → 85.2 fps (1.07x)
  - 4K: 21.5 → 22.0 fps (1.02x)

  The gain is larger here than the −3 % reported for the same change on native
  x86, which matches the expectation that divisions cost more in WebAssembly.

## 1.4.0

### Minor Changes

- [#214](https://github.com/lid-labs/hevc.js/pull/214) [`6743b5f`](https://github.com/lid-labs/hevc.js/commit/6743b5f5b08f0e8cbceaa8921ef9f40a40f6130d) Thanks [@privaloops](https://github.com/privaloops)! - Add `@hevcjs/hlsjs-plugin` — hls.js plugin for HEVC playback via the shared MSE intercept, plus the core support it needs:

  - `SourceBuffer.changeType()` is now patched: HEVC mimes are mapped to their H.264 equivalent (hls.js queues `changeType` on codec switches; passing the HEVC mime through throws `NotSupportedError` on browsers without native HEVC).
  - New opt-in `strictAppendProgress` intercept config: `updateend` for a media append only fires once that segment's first transcoded chunk has reached the real SourceBuffer, satisfying hls.js's `bufferAppendNoProgress` watchdog. Default off — dash.js/Shaka behavior unchanged.
  - The `timestampOffset` seek heuristic now flushes only on a large jump (≥0.5s) with queued segments after a first init segment was parsed, instead of on any change while busy. Fixes spurious pipeline resets on hls.js ≥1.6.6 routine alignment writes and on the initial media-time mapping of playlists starting at `EXT-X-MEDIA-SEQUENCE > 0`.

- [#216](https://github.com/lid-labs/hevc.js/pull/216) [`125c1a7`](https://github.com/lid-labs/hevc.js/commit/125c1a7d996e48c60ebbc42779c725153e65d364) Thanks [@privaloops](https://github.com/privaloops)! - Muxed A/V refusal and compute-aware ABR for hls.js:

  - Core (**behavior change**): the MSE intercept now refuses muxed audio+video HEVC mimes (an HEVC codec alongside an audio codec in the same `codecs` list, e.g. `"hvc1...,mp4a.40.2"`) instead of intercepting the video-only path and silently dropping the audio track. `isTypeSupported`/`decodingInfo` answer unsupported so players that probe the combined mime (dash.js) filter these renditions upfront; `addSourceBuffer` passes the mime through with a loud error for players that probe codecs separately (hls.js). Previously such a mime reported supported and played without audio. New `isMuxedHevcMime` export; `HEVC_CODEC_RE` no longer swallows the audio codec after a comma. `@hevcjs/dashjs-plugin` inherits this refusal through its core dependency bump.
  - Shaka plugin: the transmuxer reports muxed A/V HEVC mimes as unsupported for the same reason.
  - hls.js plugin: `attachHevcSupport` now returns a callable handle with `attachComputeAware(hls)` — compute-aware ABR capping `hls.autoLevelCapping` when the device can't transcode in real time (on by default, `adaptiveCompute: false` to opt out). Warns when `ManagedMediaSource` is present and could bypass the intercept.

- [#217](https://github.com/lid-labs/hevc.js/pull/217) [`31aaf6c`](https://github.com/lid-labs/hevc.js/commit/31aaf6c5315cb47f66272814917f8d65f513387f) Thanks [@privaloops](https://github.com/privaloops)! - Support muxed audio+video HEVC fMP4 (single `audiovideo` track) in the MSE intercept path (hls.js, dash.js), replacing the lot-A refusal.

  - Demuxer extracts the audio track (AudioSpecificConfig + raw AAC frames) alongside the video track.
  - New two-track muxer path (`generateInitAV` / `muxSegmentAV`): a moov with video (`avc1`) + audio (`mp4a`/`esds`) traks and a moof with two traf, so the transcoded H.264 video and the passed-through AAC audio re-mux into one combined A/V segment.
  - The transcoder produces a combined segment when the source init carries an audio track; the intercept advertises the combined `avc1...,mp4a...` mime and creates an A/V proxy instead of refusing.
  - Validated end-to-end: the muxed test stream plays with both video and audio (and in-buffer seeks) through hls.js.

  Scope: the muxed path runs on the main thread (the worker fast path stays video-only), and only AAC audio pass-through is implemented. Muxed segments have more than one traf, so the per-segment tfdt rebase (used for out-of-buffer seeks on video-only streams) doesn't apply — out-of-buffer seeks on muxed streams are untested. The Shaka transmuxer still reports muxed A/V mimes as unsupported (separate integration path — follow-up).

### Patch Changes

- [#209](https://github.com/lid-labs/hevc.js/pull/209) [`3751d83`](https://github.com/lid-labs/hevc.js/commit/3751d832ed615885e90630ec7f39ae260677af65) Thanks [@privaloops](https://github.com/privaloops)! - Fix regex precedence in HEVC codec detection (`/^hev1|hvc1/` matched `hvc1` anywhere in the codec string instead of only at the start) and remove dead code flagged by CodeQL (`transcodeMedia`, `getInitResult`, unused bindings and import).

- [#207](https://github.com/lid-labs/hevc.js/pull/207) [`4d09a13`](https://github.com/lid-labs/hevc.js/commit/4d09a13555f15d5f16238b6026fa0223b710af19) Thanks [@privaloops](https://github.com/privaloops)! - Harden SPS, PPS and slice header parsing against malicious bitstreams: validate picture dimensions against H.265 level 6.2 limits (§A.4.1), block sizes, bit depths, parameter set ids, reference picture set counts and indices, ref list sizes and entry point counts (§7.4.3.2.1, §7.4.3.3.1, §7.4.7.1, §7.4.8) before any allocation, array write or index. Prevents integer overflows in grid allocations, out-of-bounds reads/writes during parse, and attacker-controlled oversized allocations. Rejections are now logged under the PARSE debug category.

## 1.3.2

### Patch Changes

- [#186](https://github.com/privaloops/hevc.js/pull/186) [`0852568`](https://github.com/privaloops/hevc.js/commit/085256818fb9e04a9f9924e341d6f1aa57e5ff3f) Thanks [@privaloops](https://github.com/privaloops)! - Fix iPhone Safari: detect native HEVC via ManagedMediaSource and stop crashing when classic MediaSource is absent

  iPhone Safari only exposes `ManagedMediaSource` (iOS 17.1+). The dash.js plugin
  misdetected "no native HEVC support" there, then threw an unhandled
  `ReferenceError` inside `installMSEIntercept`, killing playback before
  `player.initialize()`. Native HEVC detection now checks
  `MediaSource ?? ManagedMediaSource` (new `getMediaSourceConstructor` export),
  and `installMSEIntercept` safely no-ops with a warning when classic
  `MediaSource` is unavailable.

## 1.3.1

### Patch Changes

- [#159](https://github.com/privaloops/hevc.js/pull/159) [`bfab7a0`](https://github.com/privaloops/hevc.js/commit/bfab7a0edf30772b2f4b2fbe5278c229e867e945) Thanks [@privaloops](https://github.com/privaloops)! - Bump the mp4box runtime dependency to ^2.4.1 so published installs pick up the updated demuxer.

## 1.3.0

### Minor Changes

- [#137](https://github.com/privaloops/hevc.js/pull/137) [`6c2bf32`](https://github.com/privaloops/hevc.js/commit/6c2bf32c7ae704a9f341d95a407bb58313dee955) Thanks [@privaloops](https://github.com/privaloops)! - Add compute-aware ABR feedback for the Shaka and dash.js plugins. **On by default.**

  Mainstream player ABR algorithms pick a variant from network bandwidth
  alone — in a normal pipeline, fetch + parse + MSE append is essentially
  free compared to the network. With these plugins we add a real
  client-side cost: WASM HEVC decode + WebCodecs H.264 encode. A variant
  can be perfectly reachable from a bandwidth standpoint and still saturate
  the device's transcode budget, draining the buffer without the ABR
  algorithm ever noticing.

  This release adds a player-agnostic decider in `@hevcjs/core`
  (`ComputeAwareDecider`) plus a perf bus (`subscribeSegmentStat`) the
  transcoder publishes to after each segment. Both plugins ship an adapter
  that subscribes to the bus and narrows the variants the host ABR is
  allowed to choose from — via Shaka's
  `player.configure({ abr: { restrictions } })` and dash.js's
  `player.updateSettings({ streaming: { abr: { maxBitrate } } })`. The
  host ABR controller is never replaced.

  Usage (Shaka — needs an extra `attachComputeAware(player)` because the
  player doesn't exist at registration time):

  ```js
  // On by default.
  const handle = registerHevcTransmuxer(shaka, { wasmUrl, workerUrl });
  const player = new shaka.Player();
  handle.attachComputeAware(player);
  // To tune: { adaptiveCompute: { targetSpeedX: 1.5, lowerAfter: 1 } }
  // To opt out: { adaptiveCompute: false }
  ```

  Usage (dash.js — wires directly, the player is already available):

  ```js
  // On by default.
  await attachHevcSupport(player, { wasmUrl, workerUrl });
  // To tune:    { adaptiveCompute: { targetSpeedX: 1.5 } }
  // To opt out: { adaptiveCompute: false }
  ```

  The Shaka handle remains callable for backwards compatibility
  (`handle()` still unregisters the transmuxer), with `unregister()` /
  `attachComputeAware(player)` exposed as methods on the same handle.

  Both plugins now also re-export `subscribeSegmentStat` and
  `SegmentPerfStat` from `@hevcjs/core` so consumers can plug their own
  telemetry on the perf bus without a separate `@hevcjs/core` dependency.

  Closes [#127](https://github.com/privaloops/hevc.js/issues/127).

## 1.2.1

### Patch Changes

- [#124](https://github.com/privaloops/hevc.js/pull/124) [`186b4ce`](https://github.com/privaloops/hevc.js/commit/186b4ce3fa54c347c1aa1d8e5ddf5ca86a5098b1) Thanks [@privaloops](https://github.com/privaloops)! - Fix Shaka Player playback stalls on HEVC streams with ABR.

  `SegmentTranscoder.prepareInit()` did not reset the per-stream encoder
  state on re-call, so a representation switch (e.g. 480p → 720p) would
  leave the previous `H264Encoder` running while `_width`/`_height` were
  overwritten — new-resolution frames went through the previous encoder
  and MSE rendered garbage from the first switch onward.

  `HevcTransmuxer` now caches the last HEVC init segment it processed and
  short-circuits when Shaka resends the exact same bytes. Without this,
  Shaka's periodic transmuxer re-checks (variant probing, init repeat on
  every segment in some flows) ran the full `prepareInit` pipeline every
  time — closing the live encoder, warming up a throwaway one, and
  forcing the next media segment to rebuild the encoder, which produced
  a visible stall every few seconds. Real representation switches arrive
  with different bytes and still go through the full path.

## 1.2.0

### Minor Changes

- [#108](https://github.com/privaloops/hevc.js/pull/108) [`e96f66b`](https://github.com/privaloops/hevc.js/commit/e96f66b48a167ff3ddd9a4cb53885c7dad34c1f6) Thanks [@privaloops](https://github.com/privaloops)! - Add `prepareInit` to the transcode worker protocol.

  `TranscodeWorkerClient` now exposes `prepareInit(data: Uint8Array): Promise<TranscodedInit>` that mirrors `SegmentTranscoder.prepareInit()` but runs inside the Web Worker. The worker handles the new `{ type: "prepareInit", data, id }` message and replies with `{ type: "initPrepared", id, initSegment, codec }` (transferable ArrayBuffer for the H.264 init segment).

  Required to let transmuxer-style plugins (Shaka Player) hand a synthesized H.264 init segment back to the host player before any media segment has been seen, while keeping the actual HEVC decode + warmup-encode off the main thread.

  No breaking change — purely additive on `TranscodeWorkerClient` and the worker message protocol.

- [#107](https://github.com/privaloops/hevc.js/pull/107) [`0e4bb47`](https://github.com/privaloops/hevc.js/commit/0e4bb47fd91c05dcce08e53bd4235d2b7fd31c63) Thanks [@privaloops](https://github.com/privaloops)! - Add Shaka Player support via the new `@hevcjs/shaka-plugin` package.

  `@hevcjs/shaka-plugin` registers a Shaka `Transmuxer` for `hev1`/`hvc1` mime types that decodes HEVC and re-encodes to H.264 fMP4 via `@hevcjs/core`. The transmuxer exposes the standard `isSupported` / `convertCodecs` hooks so Shaka handles MIME routing natively — applications that want to force the transmuxer even on browsers with native HEVC support can use Shaka's built-in `player.configure({ mediaSource: { forceTransmux: true } })`. The `registerHevcTransmuxer(shaka, config)` second argument forwards `wasmUrl` / `wasmBinaryUrl` (and other `SegmentTranscoderConfig` fields) to the underlying decoder, useful when serving the WASM from a custom path or CDN. Set `workerUrl` to route the HEVC decode + H.264 encode pipeline through a Web Worker (off-main-thread) — recommended for 4K and high-bitrate streams. Bumps the package from a no-op skeleton (0.1.0) to first functional release (0.2.0). Tracks [#101](https://github.com/privaloops/hevc.js/issues/101).

  `@hevcjs/core` exposes a new `SegmentTranscoder.prepareInit()` method that processes an HEVC init segment and immediately returns a matching H.264 fMP4 init segment by warming up the encoder with a single black frame. Required by transmuxer plugins that must hand an init segment back to their host player before any media segment has been seen (Shaka 4.x's `Transmuxer.transmux()` contract).
