# @hevcjs/mediabunny-plugin

## 0.2.1

### Patch Changes

- Updated dependencies [[`377a4ac`](https://github.com/lid-labs/hevc.js/commit/377a4ace5add82e2056ed2d5484ac4f5e0aeeedd), [`fbf0394`](https://github.com/lid-labs/hevc.js/commit/fbf03940f35141cf2b519c4be64ab5147e88d221), [`6b649c9`](https://github.com/lid-labs/hevc.js/commit/6b649c9d43daa0d31ce02a5688e04eb01d486911), [`23d6381`](https://github.com/lid-labs/hevc.js/commit/23d6381477bafae83393d9958b1faf350b327e27), [`7dd795d`](https://github.com/lid-labs/hevc.js/commit/7dd795db6bd8fa6d84a68127e2144a6544868b7a), [`4da8d56`](https://github.com/lid-labs/hevc.js/commit/4da8d560a63374e53d9ca32a189feca5c7c866a8), [`a67a3f1`](https://github.com/lid-labs/hevc.js/commit/a67a3f12209f997d9b075d47b84a661fd85eb409)]:
  - @hevcjs/core@1.10.0

## 0.2.0

### Minor Changes

- [#432](https://github.com/lid-labs/hevc.js/pull/432) [`5d8e3db`](https://github.com/lid-labs/hevc.js/commit/5d8e3db03d81c95e61f93616695bae51f86a02bb) Thanks [@privaloops](https://github.com/privaloops)! - `registerHevcDecoder()` now works with no option and no file to serve: it decodes
  in a Web Worker started from a script embedded in the package, WASM decoder
  included. The package grows to 525 KB, 189 KB gzipped.
  
  Decoding used to run on the page's thread without `workerUrl`; `worker: false`
  keeps that behaviour. `workerUrl` stays, for a Content Security Policy that
  refuses `worker-src blob:`. `wasmUrl` and `wasmBinaryUrl` now need `workerUrl` or
  `worker: false`, and are refused otherwise rather than ignored.

## 0.1.6

### Patch Changes

- Updated dependencies [[`b2c60a0`](https://github.com/lid-labs/hevc.js/commit/b2c60a0ef1785be81c71affc32dd292a4059276c)]:
  - @hevcjs/core@1.9.3

## 0.1.5

### Patch Changes

- [#404](https://github.com/lid-labs/hevc.js/pull/404) [`883d222`](https://github.com/lid-labs/hevc.js/commit/883d2223ab87270a3b9e2e430cf4ba2c03ad4dbf) Thanks [@kshmidt](https://github.com/kshmidt)! - Decoded frames carry the track's colour space, which Mediabunny reads from the container's `colr` box and the SPS. They used to take the `VideoFrame` default, BT.709 limited range, which washed out HLG and PQ video and clipped the shadows and highlights of full-range video.
- Updated dependencies [[`adb3898`](https://github.com/lid-labs/hevc.js/commit/adb3898b3eb4dfb8d500bae795da07ba74a8b00c)]:
  - @hevcjs/core@1.9.2

## 0.1.4

### Patch Changes

- [#416](https://github.com/lid-labs/hevc.js/pull/416) [`0636d02`](https://github.com/lid-labs/hevc.js/commit/0636d024365c4b8994962a15ebbd2cd49c6026b4) Thanks [@privaloops](https://github.com/privaloops)! - Package metadata: the `author` field now names the publisher, Lion informatique et Développement (LID). No code change.
- Updated dependencies [[`0636d02`](https://github.com/lid-labs/hevc.js/commit/0636d024365c4b8994962a15ebbd2cd49c6026b4)]:
  - @hevcjs/core@1.9.1

## 0.1.3

### Patch Changes

- Updated dependencies [[`3bdec74`](https://github.com/lid-labs/hevc.js/commit/3bdec74f1e1b0d7fede9ed1d9a95a08ee76813bd)]:
  - @hevcjs/core@1.9.0

## 0.1.2

### Patch Changes

- Updated dependencies [[`bba18b1`](https://github.com/lid-labs/hevc.js/commit/bba18b1b1eb24946b261d7eb9cb4167afa3703fc)]:
  - @hevcjs/core@1.8.0

## 0.1.1

### Patch Changes

- Updated dependencies [[`aeaca00`](https://github.com/lid-labs/hevc.js/commit/aeaca00476718082cbc1c015255b771f1bfd1db9), [`4019420`](https://github.com/lid-labs/hevc.js/commit/40194201645bc3124be980b4294fc60855902953), [`f26d42f`](https://github.com/lid-labs/hevc.js/commit/f26d42f0ff33a7df53c4299e758cf28d8583f1ff), [`aa43064`](https://github.com/lid-labs/hevc.js/commit/aa430646d070fec3cdea4cc4884003c3b3548b83), [`0bc5147`](https://github.com/lid-labs/hevc.js/commit/0bc5147f114d798e802d0355907cda3697b2f630), [`ed384b8`](https://github.com/lid-labs/hevc.js/commit/ed384b8186195310b43820384b22007b4f685279), [`16fff82`](https://github.com/lid-labs/hevc.js/commit/16fff829fc4e0155afdbd10346eff7f8ca349da8), [`eb2a753`](https://github.com/lid-labs/hevc.js/commit/eb2a753d0695a42142ac808631dbc99bd0a93c2b)]:
  - @hevcjs/core@1.7.0

## 0.1.0

### Minor Changes

- [#345](https://github.com/lid-labs/hevc.js/pull/345) [`37c07bd`](https://github.com/lid-labs/hevc.js/commit/37c07bd10974f84fbd3c02f73723481a1ec1001c) Thanks [@privaloops](https://github.com/privaloops)! - Decode in a Web Worker with `registerHevcDecoder({ workerUrl })`, serving `dist/decode-worker.js` next to `hevc-decode.js` and `.wasm`. Without a worker, decoding on the page's thread now yields to the event loop about every 50 ms, so decoding flat out no longer freezes the page.

- [#333](https://github.com/lid-labs/hevc.js/pull/333) [`1d98ebc`](https://github.com/lid-labs/hevc.js/commit/1d98ebc11923fa618f10f56ce83f501b32513e5e) Thanks [@privaloops](https://github.com/privaloops)! - New package: registers the hevc.js decoder with Mediabunny as a custom video decoder, for HEVC Main and Main 10 tracks WebCodecs cannot decode. `registerHevcDecoder()` leaves the profiles the browser decodes natively to WebCodecs; `force: true` claims them all.

### Patch Changes

- [#343](https://github.com/lid-labs/hevc.js/pull/343) [`87bb5a8`](https://github.com/lid-labs/hevc.js/commit/87bb5a82604d474b0cf20ecd0f3493e49e2424e9) Thanks [@privaloops](https://github.com/privaloops)! - `@hevcjs/core/decoder`: a decoder-only entry point (`HEVCDecoder` and its types) that does not pull mp4box into the app's bundle. `@hevcjs/mediabunny-plugin` imports from it, which brings an app bundle that only registers the plugin from 150 KB down to 8.4 KB minified.

- Updated dependencies [[`e922213`](https://github.com/lid-labs/hevc.js/commit/e92221374d0061885d9c3c10480b5298b7d5364e), [`87bb5a8`](https://github.com/lid-labs/hevc.js/commit/87bb5a82604d474b0cf20ecd0f3493e49e2424e9), [`c847fed`](https://github.com/lid-labs/hevc.js/commit/c847fed4b36f4828f48b19c8b3b6151fb5858fcd), [`efd3868`](https://github.com/lid-labs/hevc.js/commit/efd386812320650d9265cea26fc114be6141e5bf), [`05fdae1`](https://github.com/lid-labs/hevc.js/commit/05fdae1a88ae37cdc0c1a212a9ccec96daef6e2e), [`9e46057`](https://github.com/lid-labs/hevc.js/commit/9e460573797de74c7798857c291827de94955c45), [`141b358`](https://github.com/lid-labs/hevc.js/commit/141b358dc6f2626376b862d8d9be5d9c7931edd8), [`267b7ef`](https://github.com/lid-labs/hevc.js/commit/267b7ef421285312f607aa19b530bfb8d22aed0f), [`c5820d7`](https://github.com/lid-labs/hevc.js/commit/c5820d79227df4c62cf4d62a04d677f8e1243c3a), [`8ebcfb1`](https://github.com/lid-labs/hevc.js/commit/8ebcfb1840cd3677e29def2f2d54312aa9cefd04), [`2a60790`](https://github.com/lid-labs/hevc.js/commit/2a60790756335790d654305b71f67832803e9236), [`4174a7e`](https://github.com/lid-labs/hevc.js/commit/4174a7eb9d845f2c36ce09b0732579b3f8a1e327), [`aa242a8`](https://github.com/lid-labs/hevc.js/commit/aa242a814001274559e6bbab0256ff3695d97b40), [`58e4e5d`](https://github.com/lid-labs/hevc.js/commit/58e4e5dad6a19c2239ec12e790dfac6ac1c39ae0), [`c8100e6`](https://github.com/lid-labs/hevc.js/commit/c8100e6ff39b963dd4a04bfb1b9763397131b6d1), [`770eb45`](https://github.com/lid-labs/hevc.js/commit/770eb45440252a0a6c0db6d7ccc3a61054522d6c), [`d3a0ebf`](https://github.com/lid-labs/hevc.js/commit/d3a0ebf60c2b8b742ff64502dd415cfa5e07a7a3), [`5b23efa`](https://github.com/lid-labs/hevc.js/commit/5b23efafd382c54126e8c823d2c63f9fecf0803d)]:
  - @hevcjs/core@1.6.0
