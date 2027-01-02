<h1>
  <a href="https://www.hevcjs.dev/demo/dash.html"><img src="docs/assets/header.png" alt="hevc.js — play HEVC/H.265 in browsers without native support" width="100%"></a>
</h1>

[![Star on GitHub](https://img.shields.io/github/stars/lid-labs/hevc.js?style=for-the-badge&logo=github&label=Star%20on%20GitHub&color=ffb800)](https://github.com/lid-labs/hevc.js)
[![Live demo](https://img.shields.io/badge/Live_demo-try_it-d8127d?style=for-the-badge)](https://www.hevcjs.dev/demo/dash.html)

**If hevc.js saves you a re-encode, [star it on GitHub](https://github.com/lid-labs/hevc.js)** — it helps other developers find it.

[![Docs](https://img.shields.io/badge/Docs-hevcjs.dev-blue.svg)](https://www.hevcjs.dev/)
[![Build](https://github.com/lid-labs/hevc.js/actions/workflows/build.yml/badge.svg)](https://github.com/lid-labs/hevc.js/actions/workflows/build.yml)
[![Tests](https://github.com/lid-labs/hevc.js/actions/workflows/test.yml/badge.svg)](https://github.com/lid-labs/hevc.js/actions/workflows/test.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

##### English | [简体中文](./README.zh_CN.md)

**Play HEVC/H.265 video in browsers without native support. No plugin. No install. No server changes.**

![hevc.js playing an HEVC DASH stream in the browser — WASM transcoding to H.264 in real time, with live per-segment speed stats](docs/assets/dashjs-demo.gif)

A from-scratch HEVC decoder written in C++17, compiled to WebAssembly, with drop-in plugins for dash.js, Shaka Player and hls.js. Transcodes HEVC to H.264 in real-time, client-side, via WebCodecs inside a Web Worker. Works on Chrome, Edge, and Firefox where WebCodecs H.264 encoding is available.

**Decodes all 147 bitstreams of the official HEVC v1 conformance suite bit-exactly** — [details](#spec-conformance).

1080p @ 60fps. 336 KB WASM, ~115 KB gzip-compressed. Zero dependencies. No special server headers required. Compute-aware quality control caps the player's ABR ceiling when the device can't transcode at real-time, so the buffer never starves — automatic with the dash.js plugin, one call away with hls.js and Shaka.

Built in 8 days by one developer, assisted by AI — [read the story](https://www.developpement.ai/blog/hevcjs-decodeur-h265-navigateur-wasm).

Sister project: [av2.js](https://av2js.dev) applies the same approach to AV2, by the same author.

## Adoption

- **dash.js** — hevc.js ships as an official [HEVC playback sample](https://github.com/Dash-Industry-Forum/dash.js/pull/5028) in dash.js (5.2.1+).
- **Shaka Player** — hevc.js is documented as an [HEVC software fallback](https://github.com/shaka-project/shaka-player/pull/10395) in Shaka Player's README. The [Shaka plugin](https://www.npmjs.com/package/@hevcjs/shaka-plugin) was built after a maintainer [requested it](https://github.com/lid-labs/hevc.js/issues/101).

See [ROADMAP.md](ROADMAP.md) for what's next.

## Scope

**Covered**

- **DASH and HLS, VOD and live** — fMP4 segments, through dash.js, Shaka Player or hls.js. Live needs no extra setup: the intercept is handed segments, not the manifest, so a `type="dynamic"` MPD or a sliding playlist reaches it as a VOD one does ([details](#how-the-transcoding-works)).
- **MPEG-TS and FLV over HTTP, VOD and live, through mpegts.js** — no plugin: mpegts.js feeds a main-thread `MediaSource` by default, where the core intercept sees it ([setup](#mpegtsjs), measurements in [#395](https://github.com/lid-labs/hevc.js/issues/395)). Not with `enableWorkerForMSE` in Chromium, nor on iPhone.
- **Decoding files and extracting frames** — `@hevcjs/core/decoder` turns HEVC into YUV with no player involved, and without pulling a demuxer into your bundle. Also available as a [C API](#c-api) for native builds.

**Not covered**

- **RTSP, WebRTC, WebSocket** — RTSP needs a server relay in any browser, WebRTC does not go through MSE, and WebSocket-FLV through mpegts.js was not tested. [h265web.js](https://github.com/numberwolf/h265web.js) documents FLV, WebSocket and WebRTC/WHEP support.
- **HEVC-in-TS through hls.js** — unvalidated, see [ROADMAP.md](ROADMAP.md). HLS here means fMP4; MPEG-TS through mpegts.js is covered above.
- **Low-latency DASH and HLS** — LL-HLS, LL-DASH and chunked CMAF. The segment-at-a-time model does not apply to partial chunks. A whole segment made of several CMAF chunks plays; appending it chunk by chunk does not.

---

## JavaScript plugin

### Try it in 30 seconds (CDN, zero build)

No bundler, no file copying — load everything from public CDNs:

```html
<video id="player" controls></video>

<script src="https://cdn.dashjs.org/latest/dash.all.min.js"></script>
<script type="module">
  import { attachHevcSupport } from 'https://esm.sh/@hevcjs/dashjs-plugin@1';

  const player = dashjs.MediaPlayer().create();
  await attachHevcSupport(player, {
    wasmUrl:       'https://unpkg.com/@hevcjs/core@1/dist/wasm/hevc-decode.js',
    wasmBinaryUrl: 'https://unpkg.com/@hevcjs/core@1/dist/wasm/hevc-decode.wasm',
    workerUrl:     'https://unpkg.com/@hevcjs/core@1/dist/transcode-worker.js',
  });
  player.initialize(document.querySelector('#player'), 'https://example.com/manifest.mpd', true);
</script>
```

Cross-origin Worker and WASM loading are handled automatically. For production, prefer the npm install below (self-hosted assets, version pinning).

### Installation

[![npm downloads core](https://img.shields.io/npm/dw/@hevcjs/core?label=core)](https://www.npmjs.com/package/@hevcjs/core)
[![npm downloads dashjs-plugin](https://img.shields.io/npm/dw/@hevcjs/dashjs-plugin?label=dashjs-plugin)](https://www.npmjs.com/package/@hevcjs/dashjs-plugin)
[![npm downloads shaka-plugin](https://img.shields.io/npm/dw/@hevcjs/shaka-plugin?label=shaka-plugin)](https://www.npmjs.com/package/@hevcjs/shaka-plugin)
[![npm downloads hlsjs-plugin](https://img.shields.io/npm/dw/@hevcjs/hlsjs-plugin?label=hlsjs-plugin)](https://www.npmjs.com/package/@hevcjs/hlsjs-plugin)

```bash
npm install @hevcjs/dashjs-plugin   # dash.js
npm install @hevcjs/shaka-plugin    # Shaka Player
npm install @hevcjs/hlsjs-plugin    # hls.js
npm install @hevcjs/mediabunny-plugin  # Mediabunny (decoding, no player)
```

### Setup

The plugin relies on 3 static files from `@hevcjs/core` (installed as a transitive dependency) that must be served by your web server:

- `transcode-worker.js` — Web Worker (IIFE, standalone)
- `wasm/hevc-decode.js` — WASM glue code
- `wasm/hevc-decode.wasm` — WASM binary (Rust port, ~326 KB)
- `wasm/threads/hevc-decode.js` + `.wasm` — optional opt-in multi-threaded WASM build (only needed if you pass `threads` to `HEVCDecoder.create`; requires cross-origin isolation in browsers)

Copy them from `node_modules/@hevcjs/core/dist/` to your public directory:

```bash
cp node_modules/@hevcjs/core/dist/transcode-worker.js public/
cp node_modules/@hevcjs/core/dist/wasm/hevc-decode.js public/
cp node_modules/@hevcjs/core/dist/wasm/hevc-decode.wasm public/
```

Pass the path to the copied worker via `workerUrl` in the example below. The worker loads `hevc-decode.js` / `.wasm` from the same directory automatically.

### dash.js

```js
import dashjs from 'dashjs';
import { attachHevcSupport } from '@hevcjs/dashjs-plugin';

const player = dashjs.MediaPlayer().create();
attachHevcSupport(player, { workerUrl: './transcode-worker.js' });
player.initialize(videoElement, 'https://example.com/manifest.mpd', true);
```

### Shaka Player

```js
import shaka from 'shaka-player';
import { registerHevcTransmuxer } from '@hevcjs/shaka-plugin';

const handle = registerHevcTransmuxer(shaka, { workerUrl: './transcode-worker.js' });

const player = new shaka.Player();
await player.attach(videoElement);
handle.attachComputeAware(player);          // wire compute-aware ABR (on by default)
await player.load('https://example.com/manifest.mpd');
```

`registerHevcTransmuxer` registers a Shaka `Transmuxer` for `hev1`/`hvc1`, so Shaka handles MIME routing natively. To force transcoding even where HEVC is supported natively, use Shaka's built-in `player.configure({ mediaSource: { forceTransmux: true } })`.

`handle.attachComputeAware(player)` is what enables compute-aware quality control (see below). It's a separate call because Shaka's player instance doesn't exist at register time. Pass `adaptiveCompute: false` in the register config to opt out.

### hls.js

```js
import Hls from 'hls.js';
import { attachHevcSupport } from '@hevcjs/hlsjs-plugin';

// Before `new Hls()` — hls.js filters levels against
// MediaSource.isTypeSupported at manifest parse time.
const handle = await attachHevcSupport({ workerUrl: './transcode-worker.js' });

// Classic MediaSource is required by the transcoding path. iPhone Safari only
// has ManagedMediaSource: pinning classic MSE there would leave hls.js with no
// MediaSource at all and playback would fail, so keep its default.
const hls = new Hls({
  ...(typeof MediaSource !== 'undefined' ? { preferManagedMediaSource: false } : {}),
});
handle.attachComputeAware(hls);          // wire compute-aware ABR (on by default)
hls.attachMedia(videoElement);
hls.loadSource('https://example.com/playlist.m3u8');
```

No player instance needed to attach: hls.js keeps HEVC levels in its ladder as long as the (patched) `MediaSource.isTypeSupported` accepts them. Supported today: fMP4 HLS with video-only, demuxed-audio, or muxed audio+video renditions. For muxed A/V (single `audiovideo` track) the HEVC video is transcoded and the AAC audio is passed through, re-muxed into one combined segment (main-thread path; AAC only). Validated end-to-end with a muxed test stream. See the [plugin README](packages/hlsjs-plugin/README.md) for details.

![hevc.js playing an HEVC HLS stream through hls.js — forced WASM transcoding to H.264, with the live per-segment transcode speed reported under the player](docs/assets/hlsjs-demo.gif)

### mpegts.js

```js
import mpegts from 'mpegts.js';
import { installMSEIntercept } from '@hevcjs/core';

// Before mpegts.js creates its MediaSource. Skip it where HEVC plays natively:
// once installed, the intercept transcodes every HEVC SourceBuffer.
if (typeof MediaSource !== 'undefined' &&
    !MediaSource.isTypeSupported('video/mp4; codecs="hvc1.1.6.L93.B0"')) {
  installMSEIntercept({ workerUrl: './transcode-worker.js' });
}

const player = mpegts.createPlayer(
  { type: 'flv', isLive: true, url: 'https://example.com/live.flv' },  // or type: 'mpegts'
  { enableWorkerForMSE: false },  // the default: a MediaSource in a worker is out of the intercept's reach
);
player.attachMediaElement(videoElement);
player.load();
```

No plugin: [mpegts.js](https://github.com/xqq/mpegts.js) transmuxes MPEG-TS and FLV to fMP4 and appends it to a main-thread `MediaSource`, one SourceBuffer per track, so the intercept sees the HEVC one as it does under dash.js. Measured in a Chromium build with no HEVC decoder: TS and FLV files, live HTTP-FLV and HTTP-TS at 720p, live HTTP-FLV at 1080p, no dropped frame ([#395](https://github.com/lid-labs/hevc.js/issues/395)). Two limits: with `enableWorkerForMSE: true`, in Chromium the `MediaSource` lives in mpegts.js's worker and the HEVC SourceBuffer is refused; iPhone Safari has only `ManagedMediaSource`, where the intercept does not install. In live, mpegts.js appends 2 to 3 frames at a time, each transcoded as a segment of its own. End-to-end latency was not measured. `isTypeSupported` is the simple check here; the dash.js and hls.js plugins also probe a real SourceBuffer, since some browsers claim HEVC support they do not have.

### Mediabunny

```js
import { registerHevcDecoder } from '@hevcjs/mediabunny-plugin';

// Decodes in a worker, nothing to serve: the decoder is embedded in the package
await registerHevcDecoder();
```

Not a player plugin: it registers a custom video decoder with [Mediabunny](https://mediabunny.dev), so reading, converting and extracting frames from HEVC files works where WebCodecs cannot decode HEVC. No transcoding to H.264 here, the decoded frames go to Mediabunny as they are. Profiles the browser decodes natively are left to WebCodecs. Decoding runs in a Web Worker, or on the page's thread without `workerUrl`. See the [plugin README](packages/mediabunny-plugin/README.md).

### Decoding files without a player

When you demux the stream yourself — reading a file, extracting stills, feeding an analysis pipeline — import the decoder on its own. It carries no MSE intercept and no demuxer, so nothing pulls mp4box into your bundle:

```js
import { HEVCDecoder } from '@hevcjs/core/decoder';

const decoder = await HEVCDecoder.create();
decoder.feed(annexBAccessUnit);   // one or more complete NAL units, Annex B
for (const frame of decoder.drain()) {
  // frame.y / frame.cb / frame.cr, in display order
}
const tail = decoder.flush();     // end of stream
decoder.destroy();
```

8 and 10-bit, Main and Main 10. See the [core README](packages/core/README.md#decoder-only) for the full surface, and the [C API](#c-api) for native builds.

### How the transcoding works

1. **MSE intercept** — Patches `MediaSource.addSourceBuffer()` before the player initializes. When the player creates an HEVC SourceBuffer, we return a proxy that accepts HEVC data but feeds H.264 to the real SourceBuffer.

2. **Worker pipeline** — All heavy work runs in a Web Worker:
   - **Demux**: mp4box.js extracts raw HEVC NAL units from fMP4 segments
   - **Decode**: WASM decoder produces YUV frames (spec-compliant, pixel-perfect)
   - **Encode**: WebCodecs `VideoEncoder` compresses to H.264
   - **Mux**: Custom fMP4 muxer wraps H.264 in ISO BMFF with correct timestamps

3. **Transparent to the player** — The proxy reports `updating`, fires `updatestart`/`updateend` events, and returns real `buffered` ranges. The player's buffer management, ABR logic, and seek handling work unmodified.

**Tradeoff**: the software fallback introduces 2-3s of startup latency on the first segment (vs instant playback with native hardware decode). Once buffered, playback is smooth. When native HEVC is available, hevc.js detects it and does nothing.

**Live streams** go through the same path with no extra setup. The intercept is handed segments, not the manifest, so a `type="dynamic"` MPD or a sliding HLS playlist reaches it exactly as a VOD one does. Measured on 2026-11-06 against a real sliding window published by `tools/gen_live_streams.sh` (2s segments, 5 in the manifest, older ones deleted from disk): dash.js, Shaka and hls.js each started at the live edge and played 40-60s with no stall, no fetch of an expired segment, and the buffer evicting behind the window — including with the transcode forced onto a main thread throttled 6x, where playback caught up rather than falling behind. Not covered: the low-latency variants (LL-HLS, LL-DASH, chunked CMAF), which the segment-at-a-time model would need separate work to serve.

### Compute-aware quality control

WASM-based HEVC transcoding is significantly more expensive than native decode. On low-end CPUs at 1080p, transcoding a 2s segment can take 6s — the buffer drains at -4s per segment and playback freezes. Bandwidth-based ABR (Shaka, dash.js) doesn't see this: the network is fine, so it keeps the top variant.

The plugins fix this by piping per-segment transcode `speedX` (`segDurMs / wallClockMs`) onto a small in-process bus that the plugins consume. A player-agnostic decider observes the rolling speed, applies hysteresis, and asks the host player to narrow its variant ceiling via the player's own public ABR settings:

- **Shaka** → `player.configure({ abr: { restrictions: { maxHeight, maxBandwidth } } })`
- **dash.js** → `player.updateSettings({ streaming: { abr: { maxBitrate: { video } } } })`
- **hls.js** → `hls.autoLevelCapping`

The host ABR is never replaced — we only narrow the menu it picks from. Once headroom returns (sustained `speedX > 1.3×`), the ceiling lifts back up.

**On by default.** Pass `adaptiveCompute: false` to opt out:

```js
// Tune (defaults: measureWindow 2, lowerAfter 1, raiseAfter 6, targetSpeedX 1.3)
registerHevcTransmuxer(shaka, { adaptiveCompute: { targetSpeedX: 1.5 } });
// or
attachHevcSupport(player, { adaptiveCompute: false });
```

Telemetry hook for diagnostics — fires on every segment, not just cap changes:

```js
attachHevcSupport(player, {
  adaptiveCompute: {
    onObservation: (stat, avg, capIdx, reason) => {
      console.log(`speedX=${stat.speedX} avg=${avg} cap=${capIdx} (${reason})`);
    },
  },
});
```

`subscribeSegmentStat` is also exported from all three plugins if you want the raw perf bus.

### Browser compatibility

hevc.js transcodes HEVC to H.264 client-side. This requires two things from the browser: **WebAssembly** (to run the HEVC decoder) and **WebCodecs VideoEncoder with H.264 support** (to re-encode the decoded frames). When native HEVC is available, the plugin detects it and does nothing — zero overhead.

**Detection strategy**: `MediaSource.isTypeSupported()` can lie (Firefox on Windows reports HEVC support even when no system decoder is available). hevc.js verifies native support by actually creating a SourceBuffer — if that fails, it falls back to transcoding. On iPhone Safari (iOS 17.1+), only `ManagedMediaSource` exists — hevc.js detects native HEVC through it and defers to the browser (the transcoding path requires classic `MediaSource`). For the same reason, `forceTranscode` is ignored there for the dash.js plugin and playback stays native; Shaka's `forceTransmux` still works since Shaka feeds its own SourceBuffers.

Each browser has its own decode path on Windows, with different dependencies:

- **Chrome 107+ (Windows)** uses `D3D11VideoDecoder` → D3D11VA (DXVA) directly. Requires a GPU with HEVC hardware decoder (Intel Skylake 2015+, NVIDIA Maxwell 2nd gen / GTX 960 2015+, AMD Fiji / R9 Fury 2015+). No software fallback — if the GPU cannot decode HEVC, Chrome will not play it. Chrome < 130 also caps at 1920×1088 @ 30fps.
- **Edge (Windows)** uses `VDAVideoDecoder` → MFT (Media Foundation). **Requires an HEVC MFT registered with the system.** Without one, no HEVC regardless of GPU.
- **Firefox 134+ (Windows)** also uses MFT and has the same requirement.
- **Firefox 137+ (Linux)** decodes HEVC natively — hardware via VA-API, software via the system ffmpeg. Availability follows the distro's ffmpeg build; the SourceBuffer probe falls back to transcoding when it doesn't.
- **macOS (Safari / Chrome / Edge, and Firefox 136+)** decode HEVC natively via VideoToolbox.

| Browser + OS + condition | Native HEVC | hevc.js activates? | Transcoding works? | Why |
|---|---|---|---|---|
| **Safari 13+** (macOS/iOS) | Yes (VideoToolbox) | No — native | — | Hardware decode via macOS/iOS (iPhone: detected via `ManagedMediaSource`, iOS 17.1+) |
| **Chrome/Edge** (Mac) | Yes (VideoToolbox) | No — native | — | Native decode via macOS |
| **Firefox 136+** (Mac) | Yes (VideoToolbox) | No — native | — | Native decode via macOS |
| **Firefox < 136** (Mac) | No | **Yes** | **Yes** | Native HEVC on macOS only from Firefox 136 |
| **Chrome 107+** (Win, HEVC-capable GPU) | Yes (D3D11VA) | No — native | — | Direct GPU decode |
| **Chrome 107+** (Win, GPU without HEVC) | No | **Yes** | **Yes** | Chrome has no software HEVC fallback |
| **Edge** (Win, with system decoder) | Yes (MFT) | No — native | — | Uses the system HEVC MFT |
| **Edge** (Win, no system decoder) | No | **Yes** | **Yes** | No HEVC MFT installed |
| **Firefox 134+** (Win, with system decoder) | Yes (MFT) | No — native | — | Uses the system HEVC MFT |
| **Firefox 134+** (Win, no system decoder) | Reported but fake | **Yes** | **Yes** | dash.js and hls.js plugins: SourceBuffer probe catches the false positive, falls back to transcoding. Shaka: use `forceTransmux` |
| **Chrome/Edge 94–106** | No | **Yes** | **Yes** | HEVC not yet shipped in browser, WebCodecs H.264 encoder available |
| **Chrome/Edge < 94** | No | No | No | No WebCodecs — serve AVC content directly |
| **Chrome** (Linux, VAAPI enabled) | Variable | Sometimes | **Yes** | Depends on driver and GPU |
| **Chrome** (Linux, no VAAPI) | No | **Yes** | **Yes** | Software H.264 encode via WebCodecs |
| **Firefox 137+** (Linux, ffmpeg with HEVC) | Yes (VA-API / ffmpeg) | No — native | — | Native since Firefox 137 — hardware VA-API or system ffmpeg |
| **Firefox < 137** (Linux) | No | **Yes** | Depends | Requires a working H.264 encoder via WebCodecs — fails on headless/VM setups |

**Requirements** (supported by all modern browsers):
- **WebAssembly** + **Web Workers**
- **Secure Context** (HTTPS or localhost) — WebCodecs is not available on plain HTTP
- **WebCodecs VideoEncoder** with H.264 support — this is the main limiting factor

By default the WASM decoder is single-threaded and doesn't use `SharedArrayBuffer`, so no `Cross-Origin-Embedder-Policy` or `Cross-Origin-Opener-Policy` headers are needed — it works on any static file server. The multi-threaded WASM build is strictly opt-in (`HEVCDecoder.create({ threads: N })`, N >= 2) and uses `SharedArrayBuffer` + Workers; in browsers that requires COOP `same-origin` + COEP `require-corp` (and CSP `worker-src blob:`).

---

## C/C++ decoder

### Why a from-scratch decoder?

[libde265](https://github.com/strukturag/libde265) exists, is mature, and works. So why write another HEVC decoder?

This implementation targets a different niche on three axes:

- **Size** — 336 KB WASM (~115 KB gzipped) vs ~2 MB for libde265 compiled to WASM. 6× smaller — which matters when shipping to a browser, a microVM, or a sandboxed runtime.
- **Modernity & license** — C++17 throughout (`std::optional`, `std::shared_ptr`, `std::array`, `constexpr`), zero dependencies, **MIT-licensed** (vs LGPL for libde265 — relevant for static linking in commercial products).
- **Spec traceability** — function names mirror ITU-T H.265 section numbers, and [`docs/cross-reference.md`](docs/cross-reference.md) maps every spec section to its source file and test. Useful if you want to *understand* HEVC, not just decode it (universities, codec research, contributors).

This is **not a libde265 replacement** — libde265 is battle-tested in production (GStreamer, VLC, libheif). For embedding in browsers, microVMs, and sandboxed environments where binary size, license, or readability matter more than raw throughput, this decoder is a viable alternative.

For a side-by-side of the four ways to play HEVC in a browser — hevc.js, libde265.js, ffmpeg.wasm and h265web.js — see [HEVC in the browser: four ways, compared](https://www.hevcjs.dev/docs/comparison.html) (WASM size, license, MSE streaming, COOP/COEP requirements).

### C API

```c
#include "wasm/hevc_api.h"

HEVCDecoder* dec = hevc_decoder_create();
hevc_decoder_decode(dec, data, size);

int count = hevc_decoder_get_frame_count(dec);
for (int i = 0; i < count; i++) {
    HEVCFrame frame;
    hevc_decoder_get_frame(dec, i, &frame);
    // frame.y / frame.cb / frame.cr — YUV planes (uint16_t*)
    // frame.width / frame.height — luma dimensions
    // frame.bit_depth — 8 or 10
}

hevc_decoder_destroy(dec);
```

### API reference

```c
// Lifecycle
HEVCDecoder* hevc_decoder_create(void);
void          hevc_decoder_destroy(HEVCDecoder* dec);

// Decode a complete HEVC bitstream (Annex B format)
int hevc_decoder_decode(HEVCDecoder* dec, const uint8_t* data, size_t size);

// Incremental decode (feed NAL units progressively)
int hevc_decoder_feed(HEVCDecoder* dec, const uint8_t* data, size_t size);
int hevc_decoder_drain(HEVCDecoder* dec);

// Access decoded frames (display order)
int hevc_decoder_get_frame_count(HEVCDecoder* dec);
int hevc_decoder_get_frame(HEVCDecoder* dec, int index, HEVCFrame* frame);

// Pictures decoded with PicOutputFlag = 0 (H.265 §C.3.1): decoded, usable as
// references, never output. Read the count, then copy them out as (cvs_id,
// poc) pairs — `out` holds 2*max int32_t. The copy clears the list, and fails
// rather than truncate if `max` is too small.
int hevc_decoder_get_suppressed_picture_count(HEVCDecoder* dec);
int hevc_decoder_take_suppressed_pictures(HEVCDecoder* dec, int32_t* out, int max);

// Pictures dropped since creation: one that fails to decode, and those after
// it until the next IRAP picture. The rest of the buffer is still decoded;
// decode/feed fail only when a call decoded nothing and dropped something.
int hevc_decoder_get_dropped_picture_count(HEVCDecoder* dec);

// Byte offsets of HEVCFrame's fields, as "name:offset,...,_size:N" — for a
// caller that reads a frame out of the module's memory rather than through the
// struct, as the JavaScript wrappers do.
const char* hevc_frame_layout(void);
```

| HEVCFrame field | Type | Description |
|---|---|---|
| `y`, `cb`, `cr` | `const void*` | YUV plane pointers — `uint8_t` or `uint16_t` samples, see `bytes_per_sample` |
| `width`, `height` | `int` | Luma dimensions (conformance window applied) |
| `stride_y`, `stride_c` | `int` | Plane strides in samples |
| `chroma_width`, `chroma_height` | `int` | Chroma plane dimensions |
| `bit_depth` | `int` | 8 or 10 |
| `poc` | `int` | Picture Order Count — display order within one CVS |
| `cvs_id` | `int` | Coded video sequence; POC restarts at each IDR/BLA, so display order is `(cvs_id, poc)` |
| `bytes_per_sample` | `int` | 1 when luma and chroma are both 8-bit, else 2 |

### Build

#### Native (debug + tests)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
cd build && ctest --output-on-failure    # 220 tests
```

#### WebAssembly

```bash
pnpm build:wasm
# Output: build-wasm/hevc-decode.js + hevc-decode.wasm (336 KB, ~115 KB gzipped),
# copied into packages/core/wasm/
```

Uses a local [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html)
when `emcmake` is on the PATH — source its `emsdk_env.sh` first — and otherwise
runs `emscripten/emsdk:6.0.8`, the version CI pins, through Docker. No local SDK
install needed on that route. `WASM_BUILDER=docker` forces the container even
when an SDK is available.

### Performance

Decode speed on an Apple M4 Pro (10 performance + 4 efficiency cores), the three decode columns measured on 2026-10-30, the transcode on 2026-10-21:

| Stream | Native C++, 1 thread | Native C++, WPP threads | WASM (Node 24, V8) |
|---|---|---|---|
| **1080p**, SAO, WPP — `bbb1080_50f.265` | 203 fps | 507 fps | 145 fps |
| **4K**, SAO, WPP — `bbb4k_25f.265` | 41 fps | 94 fps | 32 fps |
| **4K**, SAO, no WPP — `bbb4k_singleslice.265` | 58 fps | — | 45 fps |

**1080p transcode** (HEVC decode + H.264 encode, in Chromium through Playwright 1.62, Shaka demo, `ABR 480p/720p/1080p` preset, 1080p variant (SAO) active in every run): 1.8–2.0x real time.

This table measures the default single-threaded WASM build, so the single-threaded native column is the one to compare it with: WASM runs at 71% of native at 1080p and 77-78% at 4K. An opt-in multi-threaded WASM build (WPP rows across Workers) is also provided in `packages/core/wasm/threads/`. The native decoder parallelises WPP rows on a pool sized to the core count, which is the third column; a stream without WPP decodes on one thread either way.

How these were measured, to reproduce or re-run:

- Streams: `tests/conformance/fixtures/` and `demo/`, all with SAO enabled — check with `hevc-decode <file> --dump-headers`.
- Native: Release build, Apple clang 17.0.0, `hevc-bench <file> -n 7`, best of three such rounds. The 1-thread column runs with `HEVC_THREADS=1`, the WPP-threads column with the pool at the core count.
- `hevc-bench` times the decode and nothing else. The figures published before 2026-10-30 came from `hevc-decode <file> -o /dev/null`, whose reported time also covers writing the frames out and runs about 20% slower on the same binary — 320 ms against 264 ms on `bbb1080_50f.265`, same machine and day — so this table is not comparable with the earlier one.
- The machine was running other work that day, so each figure is the best of many runs rather than a median: other load can only make a run slower, which makes these lower bounds. Between rounds the single-threaded figures moved by under 4%; the multi-threaded 4K figure moved by up to 2x until the machine quietened, after which five consecutive rounds landed within 5%, and that is the figure above.
- WASM: the shipped `packages/core/wasm/hevc-decode.wasm` (emsdk 6.0.8), `node tools/bench_wasm.cjs <file> packages/core/wasm` on Node 24.4.1, best of three runs of its best-of-3. V8 is Chrome's engine, but this is not a measurement inside Chrome.
- Transcode: `speedX` (segment duration over transcode time) printed by the unthrottled case of `tests/e2e/compute-cap.spec.ts`, three runs, six segments of 2s.

### Spec conformance

Implemented per **ITU-T H.265 (v8, 08/2021)** — 716 pages, transcribed directly from the spec.

**All 147 bitstreams of the JCT-VC HEVC v1 conformance suite decode bit-exactly.** For each stream, the MD5 of the decoded YUV equals the MD5 of the HM reference decoder's output, shipped with the stream by the JCT-VC. The suite covers the Main and Main 10 profiles: coding tools, slices and dependent slice segments, tiles, WPP, PCM, scaling lists, long-term references, picture output order. Measured on 2026-10-25, `main` at 8417151, Release build. For comparison, ffmpeg 9.0.2 run through the same script matches 143: it does not support `TSUNEQBD_A_MAIN10_Technicolor_2`, whose luma and chroma bit depths differ, and its output differs from the reference on `SAODBLK_A_MainConcept_4`, `SAODBLK_B_MainConcept_4` and `VPSSPSPPS_A_MainConcept_1`.

Anyone can reproduce it — the script downloads the suite from the ITU site, about 140 MB:

```bash
tools/run_conformance.sh build/hevc-decode /tmp/hevc-conformance
```

25 of these streams are committed in `tests/conformance/fixtures/` and run as oracle tests by CI on every pull request; the WASM build is checked to decode them exactly like the native one.

Each spec section is mapped 1:1 to its source file and test in [`docs/cross-reference.md`](docs/cross-reference.md).

| Feature | Status |
|---|---|
| CABAC arithmetic decoding (§9.3) | Complete |
| 35 intra prediction modes (§8.4) | Complete |
| Inter prediction — merge, AMVP, TMVP (§8.5) | Complete |
| 8-tap luma / 4-tap chroma interpolation (§8.5.3) | Complete |
| Weighted prediction — default + explicit (§8.5.3.3) | Complete |
| Inverse transform — DCT 4-32, DST 4 (§8.6) | Complete |
| Scaling lists (§8.6.3) | Complete |
| Deblocking filter (§8.7.2) | Complete |
| SAO — edge + band offset (§8.7.3) | Complete |
| 10-bit decoding (Main 10 profile) | Complete |
| Multi-slice (dependent + independent) | Complete |
| Tiles | Parsed + sequential decode |
| WPP (Wavefront Parallel Processing) | Complete |
| Output order — `PicOutputFlag` (§C.3.1), RASL suppression (§8.1) | Complete |

---

## Architecture

```
hevc.js/
├── src/                    C++17 HEVC decoder (ITU-T H.265 spec-compliant)
│   ├── bitstream/          Annex B parsing, NAL units, RBSP, Exp-Golomb
│   ├── syntax/             VPS, SPS, PPS, slice header parsing
│   ├── decoding/           CABAC, coding tree, intra/inter prediction, transform
│   ├── filters/            Deblocking filter, SAO
│   ├── common/             Types, Picture buffer, thread pool
│   └── wasm/               C API, Emscripten bindings
│
├── packages/
│   ├── core/               @hevcjs/core — WASM decoder + transcoding pipeline
│   ├── dashjs-plugin/      @hevcjs/dashjs-plugin — dash.js plugin
│   ├── shaka-plugin/       @hevcjs/shaka-plugin — Shaka Player plugin
│   ├── hlsjs-plugin/       @hevcjs/hlsjs-plugin — hls.js plugin
│   └── mediabunny-plugin/  @hevcjs/mediabunny-plugin — Mediabunny custom decoder
│
├── demo/                   Browser demos (DASH + HLS)
└── tests/                  Unit tests + oracle tests (MD5 of the decoded YUV)
```

## Demos

**[Live demos](https://hevcjs.dev/demo/)** — try each plugin in your browser:

| Demo | Description |
|---|---|
| [Decoder](https://hevcjs.dev/demo/) | Raw WASM decoder — drop a .265 file, frame-by-frame playback |
| [dash.js](https://hevcjs.dev/demo/dash.html) | HEVC DASH streams via dash.js + WASM transcoding |
| [Shaka](https://hevcjs.dev/demo/shaka.html) | HEVC DASH streams via Shaka Player + WASM transcoding |
| [hls.js](https://hevcjs.dev/demo/hls.html) | HEVC HLS streams (ABR + audio) via hls.js + WASM transcoding |
| [mpegts.js](https://hevcjs.dev/demo/mpegts.html) | HEVC over MPEG-TS and FLV via mpegts.js + the core MSE intercept, no plugin |
| [Mediabunny](https://hevcjs.dev/demo/mediabunny.html) | HEVC files (8 and 10-bit) read and decoded by Mediabunny, hevc.js as its decoder — or drop your own file |

**Docs:** [dash.js plugin](https://hevcjs.dev/docs/dashjs-plugin.html) · [Shaka plugin](https://hevcjs.dev/docs/shaka-plugin.html) · [hls.js plugin](https://hevcjs.dev/docs/hlsjs-plugin.html) · [Mediabunny plugin](https://hevcjs.dev/docs/mediabunny-plugin.html)

Each demo includes a **"Force transcoding"** toggle to bypass native HEVC detection — useful for testing the WASM pipeline on browsers that already support HEVC. Add `?force=1` to the page URL to have it checked on arrival. On iPhone Safari, which exposes only `ManagedMediaSource`, the toggle stays available on the Shaka demo only (`shaka.html?force=1`): the dash.js and hls.js plugins, and the mpegts.js demo, go through the MSE intercept, which needs classic `MediaSource`.

### Run locally

```bash
pnpm install
pnpm build:demo     # Builds WASM + JS bundles + copies assets
npx serve demo      # Open http://localhost:3000
```

## Contributors

Thanks goes to these people ([emoji key](https://allcontributors.org/docs/en/emoji-key)):

<table>
  <tr>
    <td align="center">
      <a href="https://github.com/privaloops">
        <img src="https://github.com/privaloops.png" width="80" alt="privaloops" /><br />
        <sub><b>Thibaut Lion</b></sub>
      </a><br />
      💻 📖 🤔 👀 🚇 ⚠️ 🚧
    </td>
    <td align="center">
      <a href="https://github.com/kasty">
        <img src="https://github.com/kasty.png" width="80" alt="kasty" /><br />
        <sub><b>Marie</b></sub>
      </a><br />
      🤔 👀 ⚠️
    </td>
  </tr>
</table>

## License

MIT — see [LICENSE](LICENSE). hevc.js is developed and maintained by Lion informatique et Développement (LID).

HEVC/H.265 may be covered by patents managed by Access Advance and other patent pools. This software is an independent implementation and does not include or grant any patent license. Users are responsible for evaluating patent obligations in their jurisdiction and use case.

Media samples use [Big Buck Bunny](https://peach.blender.org/) (CC-BY 3.0, Blender Foundation). See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) for full attribution.
