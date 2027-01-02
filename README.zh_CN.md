<h1>
  <a href="https://www.hevcjs.dev/demo/dash.html"><img src="docs/assets/header.png" alt="hevc.js — 在没有原生支持的浏览器中播放 HEVC/H.265" width="100%"></a>
</h1>

[![Star on GitHub](https://img.shields.io/github/stars/lid-labs/hevc.js?style=for-the-badge&logo=github&label=Star%20on%20GitHub&color=ffb800)](https://github.com/lid-labs/hevc.js)
[![Live demo](https://img.shields.io/badge/Live_demo-try_it-d8127d?style=for-the-badge)](https://www.hevcjs.dev/demo/dash.html)

**如果 hevc.js 帮你省去了重新编码,请[在 GitHub 上点个 Star](https://github.com/lid-labs/hevc.js)**,让更多开发者找到它。

[![Docs](https://img.shields.io/badge/Docs-hevcjs.dev-blue.svg)](https://www.hevcjs.dev/)
[![Build](https://github.com/lid-labs/hevc.js/actions/workflows/build.yml/badge.svg)](https://github.com/lid-labs/hevc.js/actions/workflows/build.yml)
[![Tests](https://github.com/lid-labs/hevc.js/actions/workflows/test.yml/badge.svg)](https://github.com/lid-labs/hevc.js/actions/workflows/test.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

##### [English](./README.md) | 简体中文

**让浏览器在没有原生支持的情况下播放 HEVC/H.265 视频。无需插件,无需安装,无需修改服务器配置。**

![hevc.js 在浏览器中播放 HEVC DASH 流 — WASM 实时转码为 H.264,并实时显示每段转码速度](docs/assets/dashjs-demo.gif)

一个用 C++17 从零开始编写的 HEVC 解码器,编译为 WebAssembly,并附带开箱即用的 dash.js、Shaka Player 和 hls.js 插件。在 Web Worker 中通过 WebCodecs 实时将 HEVC 转码为 H.264,完全在客户端完成。可在所有支持 WebCodecs H.264 编码的 Chrome、Edge 和 Firefox 上运行。

**逐比特正确解码官方 HEVC v1 一致性测试集的全部 147 个比特流** — [详情](#规范一致性)。

1080p @ 60fps。WASM 体积 336 KB,gzip 后约 115 KB。零依赖。无需特殊服务器标头。

由一名开发者在 AI 协助下用 8 天构建完成 — [阅读完整故事](https://www.developpement.ai/blog/hevcjs-decodeur-h265-navigateur-wasm)。

姊妹项目:[av2.js](https://av2js.dev) 由同一作者开发,将同样的思路用于 AV2。

## 采用情况

- **dash.js** — hevc.js 已作为官方 [HEVC 播放示例](https://github.com/Dash-Industry-Forum/dash.js/pull/5028) 收录于 dash.js(5.2.1+)。
- **Shaka Player** — hevc.js 已作为 [HEVC 软件回退方案](https://github.com/shaka-project/shaka-player/pull/10395) 收录于 Shaka Player 的 README。[Shaka 插件](https://www.npmjs.com/package/@hevcjs/shaka-plugin) 是应维护者的[请求](https://github.com/lid-labs/hevc.js/issues/101)而开发的。

后续计划见 [ROADMAP.md](ROADMAP.md)。

## 适用范围

**已支持**

- **DASH 和 HLS，点播与直播** — fMP4 分片，通过 dash.js、Shaka Player 或 hls.js 播放。直播无需额外配置：拦截层拿到的是分片而不是 manifest，所以 `type="dynamic"` 的 MPD 或滑动窗口播放列表与点播走同一条路径（详见[转码工作原理](#转码工作原理)）。
- **通过 mpegts.js 播放 HTTP 上的 MPEG-TS 和 FLV，点播与直播** — 无需插件：mpegts.js 默认在主线程使用 `MediaSource`，核心拦截层能够拦截到它（测试结果见 [#395](https://github.com/lid-labs/hevc.js/issues/395)）。在 Chromium 中启用 `enableWorkerForMSE` 时以及在 iPhone 上不可用。
- **解码文件与提取帧** — `@hevcjs/core/decoder` 将 HEVC 解码为 YUV，不需要播放器，也不会将解复用器打进你的构建产物。原生构建可使用 [C API](#c-api)。

**不支持**

- **RTSP、WebRTC、WebSocket** — 任何浏览器中 RTSP 都需要服务器中转，WebRTC 不经过 MSE，通过 mpegts.js 的 WebSocket-FLV 尚未测试。[h265web.js](https://github.com/numberwolf/h265web.js) 的文档声明支持 FLV、WebSocket 和 WebRTC/WHEP。
- **通过 hls.js 的 HEVC-in-TS** — 尚未验证，见 [ROADMAP.md](ROADMAP.md)。这里的 HLS 指 fMP4；通过 mpegts.js 的 MPEG-TS 见上文。
- **低延迟 DASH 和 HLS** — LL-HLS、LL-DASH 和分块 CMAF。按分片转码的模式不适用于部分分块。由多个 CMAF 分块组成的完整分片可以播放；逐块追加则不支持。

---

## JavaScript 插件

### 30 秒快速体验(CDN,零构建)

无需打包工具,无需复制文件 — 全部资源从公共 CDN 加载:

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

跨域 Worker 与 WASM 加载会自动处理。生产环境建议使用下面的 npm 安装方式(自托管资源、锁定版本)。

### 安装

[![npm downloads core](https://img.shields.io/npm/dw/@hevcjs/core?label=core)](https://www.npmjs.com/package/@hevcjs/core)
[![npm downloads dashjs-plugin](https://img.shields.io/npm/dw/@hevcjs/dashjs-plugin?label=dashjs-plugin)](https://www.npmjs.com/package/@hevcjs/dashjs-plugin)
[![npm downloads shaka-plugin](https://img.shields.io/npm/dw/@hevcjs/shaka-plugin?label=shaka-plugin)](https://www.npmjs.com/package/@hevcjs/shaka-plugin)
[![npm downloads hlsjs-plugin](https://img.shields.io/npm/dw/@hevcjs/hlsjs-plugin?label=hlsjs-plugin)](https://www.npmjs.com/package/@hevcjs/hlsjs-plugin)

```bash
npm install @hevcjs/dashjs-plugin   # dash.js
npm install @hevcjs/shaka-plugin    # Shaka Player
npm install @hevcjs/hlsjs-plugin    # hls.js
```

### 配置

插件依赖 `@hevcjs/core`(作为传递依赖自动安装)中的 3 个静态文件,这些文件必须由你的 Web 服务器提供:

- `transcode-worker.js` — Web Worker(IIFE 格式,独立运行)
- `wasm/hevc-decode.js` — WASM 胶水代码
- `wasm/hevc-decode.wasm` — WASM 二进制文件(Rust 移植版,约 326 KB)
- `wasm/threads/hevc-decode.js` + `.wasm` — 可选的显式开启多线程 WASM 构建(只有向 `HEVCDecoder.create` 传 `threads` 时才需要;浏览器中需要跨源隔离)

将它们从 `node_modules/@hevcjs/core/dist/` 复制到你的公共目录:

```bash
cp node_modules/@hevcjs/core/dist/transcode-worker.js public/
cp node_modules/@hevcjs/core/dist/wasm/hevc-decode.js public/
cp node_modules/@hevcjs/core/dist/wasm/hevc-decode.wasm public/
```

在下方示例中通过 `workerUrl` 传入 Worker 文件的路径。Worker 会自动从同一目录加载 `hevc-decode.js` 和 `.wasm`。

### dash.js

```js
import dashjs from 'dashjs';
import { attachHevcSupport } from '@hevcjs/dashjs-plugin';

const player = dashjs.MediaPlayer().create();
attachHevcSupport(player, { workerUrl: './transcode-worker.js' });
player.initialize(videoElement, 'https://example.com/manifest.mpd', true);
```

### hls.js

```js
import Hls from 'hls.js';
import { attachHevcSupport } from '@hevcjs/hlsjs-plugin';

// 必须在 `new Hls()` 之前调用 — hls.js 在解析清单时
// 会用 MediaSource.isTypeSupported 过滤清晰度层级。
const handle = await attachHevcSupport({ workerUrl: './transcode-worker.js' });

// 转码路径需要经典 MediaSource。iPhone Safari 只提供 ManagedMediaSource:
// 在这类浏览器上强制使用经典 MSE,会让 hls.js 完全没有可用的 MediaSource,
// 导致播放失败,因此保留其默认值。
const hls = new Hls({
  ...(typeof MediaSource !== 'undefined' ? { preferManagedMediaSource: false } : {}),
});
handle.attachComputeAware(hls);          // 计算感知 ABR(默认开启)
hls.attachMedia(videoElement);
hls.loadSource('https://example.com/playlist.m3u8');
```

目前支持 fMP4 HLS:纯视频、音视频分离,以及音视频混装(muxed)的多码率流。对于混装轨道(单个 audiovideo 轨),HEVC 视频会被转码,AAC 音频直接透传,再重新封装为一个合并分片(主线程路径,仅支持 AAC)。详见[插件 README](packages/hlsjs-plugin/README.md)(英文)。

![hevc.js 通过 hls.js 播放 HEVC HLS 流 — 强制 WASM 转码为 H.264,并在播放器下方实时显示每段转码速度](docs/assets/hlsjs-demo.gif)

### 不依赖播放器解码文件

如果你自己做解复用 — 读取文件、提取单帧、接入分析流水线 — 可以单独引入解码器。它不包含 MSE 拦截也不包含解复用器，因此不会把 mp4box 打进你的构建产物：

```js
import { HEVCDecoder } from '@hevcjs/core/decoder';

const decoder = await HEVCDecoder.create();
decoder.feed(annexBAccessUnit);   // 一个或多个完整的 NAL 单元，Annex B
for (const frame of decoder.drain()) {
  // frame.y / frame.cb / frame.cr，按显示顺序
}
const tail = decoder.flush();     // 流结束
decoder.destroy();
```

支持 8 bit 和 10 bit，Main 与 Main 10。完整接口见 [core README](packages/core/README.md#decoder-only)，原生构建见 [C API](#c-api)。

### 转码工作原理

1. **MSE 拦截** — 在播放器初始化前对 `MediaSource.addSourceBuffer()` 打补丁。当播放器创建 HEVC SourceBuffer 时,我们返回一个代理对象,它接收 HEVC 数据但向真正的 SourceBuffer 推送 H.264。

2. **Worker 流水线** — 所有重活都在 Web Worker 中执行:
   - **解封装**:mp4box.js 从 fMP4 分片中提取原始 HEVC NAL 单元
   - **解码**:WASM 解码器输出 YUV 帧(符合规范,逐像素精确)
   - **编码**:WebCodecs `VideoEncoder` 将其压缩为 H.264
   - **封装**:自定义 fMP4 muxer 用正确的时间戳将 H.264 包装为 ISO BMFF

3. **对播放器透明** — 代理会上报 `updating` 状态,触发 `updatestart`/`updateend` 事件,并返回真实的 `buffered` 范围。播放器的缓冲管理、ABR 逻辑和 seek 处理都无需修改即可正常工作。

**权衡**:软件回退会在第一个分片上引入 2-3 秒的启动延迟(相比原生硬件解码的即时播放)。一旦缓冲完成,播放是流畅的。当原生 HEVC 可用时,hevc.js 会检测到并不做任何处理。

### 浏览器兼容性

hevc.js 在客户端将 HEVC 转码为 H.264。这需要浏览器提供两样东西:**WebAssembly**(用于运行 HEVC 解码器)和 **支持 H.264 的 WebCodecs VideoEncoder**(用于重新编码解码后的帧)。当原生 HEVC 可用时,插件检测到后不做任何事 — 零开销。

**检测策略**:`MediaSource.isTypeSupported()` 可能会撒谎(Windows 上的 Firefox 即使没有可用的系统解码器也会上报 HEVC 支持)。hevc.js 通过实际创建一个 SourceBuffer 来验证原生支持 — 如果失败,就回退到转码。

每个浏览器在 Windows 上都有自己的解码路径,依赖也各不相同:

- **Chrome 107+(Windows)** 直接使用 `D3D11VideoDecoder` → D3D11VA(DXVA)。需要支持 HEVC 硬件解码的 GPU(Intel Skylake 2015+、NVIDIA Maxwell 2nd gen / GTX 960 2015+、AMD Fiji / R9 Fury 2015+)。没有软件回退 — 如果 GPU 无法解码 HEVC,Chrome 就无法播放。Chrome < 130 还有 1920×1088 @ 30fps 的上限。
- **Edge(Windows)** 使用 `VDAVideoDecoder` → MFT(Media Foundation)。**需要在系统中注册的 HEVC MFT。** 没有它,无论 GPU 如何都没有 HEVC。
- **Firefox 134+(Windows)** 也使用 MFT,有相同的要求。
- **Firefox 137+(Linux)** 原生解码 HEVC — 通过 VA-API 硬件解码,通过系统 ffmpeg 软件解码。可用性取决于发行版的 ffmpeg 构建;不可用时,SourceBuffer 探测会回退到转码。
- **macOS(Safari / Chrome / Edge,以及 Firefox 136+)** 通过 VideoToolbox 原生解码 HEVC。

| 浏览器 + 系统 + 条件 | 原生 HEVC | hevc.js 激活? | 转码可用? | 说明 |
|---|---|---|---|---|
| **Safari 13+**(macOS/iOS) | 是(VideoToolbox) | 否 — 原生 | — | 通过 macOS/iOS 硬件解码 |
| **Chrome/Edge**(Mac) | 是(VideoToolbox) | 否 — 原生 | — | 通过 macOS 原生解码 |
| **Firefox 136+**(Mac) | 是(VideoToolbox) | 否 — 原生 | — | 通过 macOS 原生解码 |
| **Firefox < 136**(Mac) | 否 | **是** | **是** | macOS 上的原生 HEVC 自 Firefox 136 起才有 |
| **Chrome 107+**(Win,支持 HEVC 的 GPU) | 是(D3D11VA) | 否 — 原生 | — | 直接 GPU 解码 |
| **Chrome 107+**(Win,GPU 不支持 HEVC) | 否 | **是** | **是** | Chrome 没有 HEVC 软件回退 |
| **Edge**(Win,有系统解码器) | 是(MFT) | 否 — 原生 | — | 使用系统 HEVC MFT |
| **Edge**(Win,无系统解码器) | 否 | **是** | **是** | 未安装 HEVC MFT |
| **Firefox 134+**(Win,有系统解码器) | 是(MFT) | 否 — 原生 | — | 使用系统 HEVC MFT |
| **Firefox 134+**(Win,无系统解码器) | 上报但是假的 | **是** | **是** | SourceBuffer 探测会捕获这个误报,回退到转码 |
| **Chrome/Edge 94–106** | 否 | **是** | **是** | 浏览器尚未支持 HEVC,但 WebCodecs H.264 编码器已可用 |
| **Chrome/Edge < 94** | 否 | 否 | 否 | 没有 WebCodecs — 直接提供 AVC 内容 |
| **Chrome**(Linux,启用 VAAPI) | 视情况 | 有时 | **是** | 取决于驱动和 GPU |
| **Chrome**(Linux,无 VAAPI) | 否 | **是** | **是** | 通过 WebCodecs 进行软件 H.264 编码 |
| **Firefox 137+**(Linux,ffmpeg 支持 HEVC) | 是(VA-API / ffmpeg) | 否 — 原生 | — | 自 Firefox 137 起原生支持 — VA-API 硬件解码或系统 ffmpeg |
| **Firefox < 137**(Linux) | 否 | **是** | 视情况 | 需要通过 WebCodecs 提供可用的 H.264 编码器 — 在无头/虚拟机环境下会失败 |

**要求**(所有现代浏览器都支持):
- **WebAssembly** + **Web Workers**
- **安全上下文**(HTTPS 或 localhost)— WebCodecs 在普通 HTTP 下不可用
- **支持 H.264 的 WebCodecs VideoEncoder** — 这是主要的限制因素

无需 `Cross-Origin-Embedder-Policy` 或 `Cross-Origin-Opener-Policy` 标头 — WASM 解码器是单线程的,不使用 `SharedArrayBuffer`。可在任何静态文件服务器上工作。

---

## C/C++ 解码器

### 为什么要从零开始写一个解码器?

[libde265](https://github.com/strukturag/libde265) 已经存在,成熟,而且能用。那为什么还要再写一个 HEVC 解码器?

这个实现在三个维度上瞄准了不同的细分市场:

- **体积** — 编译为 WASM 后只有 336 KB(gzip 后约 115 KB),而 libde265 编译到 WASM 大约 2 MB。**小 6 倍** — 这在向浏览器、microVM 或沙盒运行时分发时很关键。
- **现代化与许可证** — 全代码使用 C++17(`std::optional`、`std::shared_ptr`、`std::array`、`constexpr`),零依赖,**MIT 许可证**(libde265 是 LGPL — 这对在商业产品中静态链接很重要)。
- **规范可追溯性** — 函数命名直接对应 ITU-T H.265 规范的章节号,且 [`docs/cross-reference.md`](docs/cross-reference.md) 把每个规范章节映射到对应的源文件和测试。如果你想 *理解* HEVC 而不只是解码它,这很有用(高校、编解码器研究、贡献者)。

这 **不是 libde265 的替代品** — libde265 在生产环境中久经考验(GStreamer、VLC、libheif)。但对于在浏览器、microVM 和沙盒环境中嵌入,当二进制大小、许可证或可读性比原始吞吐量更重要时,这个解码器是一个可行的替代方案。

### C API

```c
#include "wasm/hevc_api.h"

HEVCDecoder* dec = hevc_decoder_create();
hevc_decoder_decode(dec, data, size);

int count = hevc_decoder_get_frame_count(dec);
for (int i = 0; i < count; i++) {
    HEVCFrame frame;
    hevc_decoder_get_frame(dec, i, &frame);
    // frame.y / frame.cb / frame.cr — YUV 平面(uint16_t*)
    // frame.width / frame.height — 亮度尺寸
    // frame.bit_depth — 8 或 10
}

hevc_decoder_destroy(dec);
```

### API 参考

```c
// 生命周期
HEVCDecoder* hevc_decoder_create(void);
void          hevc_decoder_destroy(HEVCDecoder* dec);

// 解码完整的 HEVC 比特流(Annex B 格式)
int hevc_decoder_decode(HEVCDecoder* dec, const uint8_t* data, size_t size);

// 增量解码(逐步喂入 NAL 单元)
int hevc_decoder_feed(HEVCDecoder* dec, const uint8_t* data, size_t size);
int hevc_decoder_drain(HEVCDecoder* dec);

// 访问已解码的帧(显示顺序)
int hevc_decoder_get_frame_count(HEVCDecoder* dec);
int hevc_decoder_get_frame(HEVCDecoder* dec, int index, HEVCFrame* frame);
```

| HEVCFrame 字段 | 类型 | 说明 |
|---|---|---|
| `y`、`cb`、`cr` | `const uint16_t*` | YUV 平面指针 |
| `width`、`height` | `int` | 亮度尺寸(已应用 conformance window) |
| `stride_y`、`stride_c` | `int` | 平面 stride(以采样为单位) |
| `bit_depth` | `int` | 8 或 10 |
| `poc` | `int` | 图像顺序计数(显示顺序) |

### 构建

#### 原生(调试 + 测试)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
cd build && ctest --output-on-failure    # 153 个测试
```

#### WebAssembly

```bash
pnpm build:wasm
# 输出:build-wasm/hevc-decode.js + hevc-decode.wasm(336 KB,gzip 后约 115 KB),
# 并复制到 packages/core/wasm/
```

若 `emcmake` 已在 PATH 中,则使用本地 [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html)
(需先加载其 `emsdk_env.sh`);否则通过 Docker 运行 CI 所固定的 `emscripten/emsdk:6.0.8`,
此路径无需安装本地 SDK。设置 `WASM_BUILDER=docker` 可强制使用容器。

### 性能

解码速度,在 Apple M4 Pro(10 个性能核 + 4 个能效核)上测得:三个解码列为 2026-10-30,转码为 2026-10-21。

| 码流 | 原生 C++,单线程 | 原生 C++,WPP 多线程 | WASM(Node 24,V8) |
|---|---|---|---|
| **1080p**,SAO,WPP — `bbb1080_50f.265` | 203 fps | 507 fps | 145 fps |
| **4K**,SAO,WPP — `bbb4k_25f.265` | 41 fps | 94 fps | 32 fps |
| **4K**,SAO,无 WPP — `bbb4k_singleslice.265` | 58 fps | — | 45 fps |

**1080p 转码**(HEVC 解码 + H.264 编码,通过 Playwright 1.62 在 Chromium 中运行,Shaka 演示页,`ABR 480p/720p/1080p` 预设,每次运行中均为 1080p 码流(SAO)):1.8–2.0 倍实时。

上表测的是默认单线程 WASM 构建,因此应与单线程原生列对比:WASM 在 1080p 下达到原生的 71%,在 4K 下为 77-78%。此外 `packages/core/wasm/threads/` 还提供显式开启的 WASM 多线程构建(按 WPP 行跨 Worker 并行)。原生解码器在一个与核心数相同大小的线程池上并行解码 WPP 行,即第三列;没有 WPP 的码流在两种情况下都只用一个线程。

测量方法(英文 README 中有完整说明):原生为 Release 构建(Apple clang 17.0.0),`hevc-bench <file> -n 7`,取三轮中的最佳值;单线程列使用 `HEVC_THREADS=1` 运行,WPP 多线程列的线程池大小等于核心数。`hevc-bench` 只计时解码本身;2026-10-30 之前公布的数字来自 `hevc-decode <file> -o /dev/null`,其报告的时间还包含写出帧,在同一二进制上慢约 20%(同机同日,`bbb1080_50f.265` 为 320 ms 对 264 ms),因此本表与早先的表不可比。当日机器上有其他负载,故每个数字取多次运行中的最佳值而非中位数:外部负载只会让某次运行更慢,因此这些是下界。WASM 为发布的 `packages/core/wasm/hevc-decode.wasm`(emsdk 6.0.8),在 Node 24.4.1 上运行 `node tools/bench_wasm.cjs <file> packages/core/wasm`,取三次(每次取 3 次中最佳)的最佳值;这不是在 Chrome 内的测量。转码数据来自 `tests/e2e/compute-cap.spec.ts` 未限速用例输出的 `speedX`,3 次运行,共 6 个 2 秒分片。

### 规范一致性

按 **ITU-T H.265(v8,08/2021)** 实现 — 716 页规范直接转录为代码。

**JCT-VC HEVC v1 一致性测试集的全部 147 个比特流均逐比特正确解码。** 每个比特流解码得到的 YUV 的 MD5,都与 JCT-VC 随比特流提供的 HM 参考解码器输出的 MD5 一致。该测试集覆盖 Main 和 Main 10 档次:编码工具、slice 与依赖 slice 段、tile、WPP、PCM、缩放列表、长期参考帧、图像输出顺序。测量于 2026-10-25,`main` 位于 8417151,Release 构建。作为对比,ffmpeg 9.0.2 用同一脚本测得 143 个:它不支持亮度与色度位深不同的 `TSUNEQBD_A_MAIN10_Technicolor_2`,并且在 `SAODBLK_A_MainConcept_4`、`SAODBLK_B_MainConcept_4` 和 `VPSSPSPPS_A_MainConcept_1` 上的输出与参考不同。

任何人都可以复现 — 该脚本会从 ITU 网站下载测试集,约 140 MB:

```bash
tools/run_conformance.sh build/hevc-decode /tmp/hevc-conformance
```

其中 25 个比特流已提交到 `tests/conformance/fixtures/`,CI 在每个 pull request 上将其作为 oracle 测试运行,并检查 WASM 构建与原生构建的解码结果完全一致。

每个规范章节都在 [`docs/cross-reference.md`](docs/cross-reference.md) 中 1:1 映射到对应的源文件和测试。

| 特性 | 状态 |
|---|---|
| CABAC 算术解码(§9.3) | 完成 |
| 35 种帧内预测模式(§8.4) | 完成 |
| 帧间预测 — merge、AMVP、TMVP(§8.5) | 完成 |
| 8-tap 亮度 / 4-tap 色度插值(§8.5.3) | 完成 |
| 加权预测 — 默认 + 显式(§8.5.3.3) | 完成 |
| 反变换 — DCT 4-32、DST 4(§8.6) | 完成 |
| 缩放列表(§8.6.3) | 完成 |
| 去块滤波(§8.7.2) | 完成 |
| SAO — 边缘 + 带偏移(§8.7.3) | 完成 |
| 10-bit 解码(Main 10 profile) | 完成 |
| 多 slice(dependent + independent) | 完成 |
| Tiles | 已解析 + 顺序解码 |
| WPP(波前并行处理) | 完成 |

---

## 架构

```
hevc.js/
├── src/                    C++17 HEVC 解码器(符合 ITU-T H.265 规范)
│   ├── bitstream/          Annex B 解析、NAL 单元、RBSP、Exp-Golomb
│   ├── syntax/             VPS、SPS、PPS、slice header 解析
│   ├── decoding/           CABAC、coding tree、帧内/帧间预测、变换
│   ├── filters/            去块滤波、SAO
│   ├── common/             类型、Picture 缓冲区、线程池
│   └── wasm/               C API、Emscripten 绑定
│
├── packages/
│   ├── core/               @hevcjs/core — WASM 解码器 + 转码流水线
│   └── dashjs-plugin/      @hevcjs/dashjs-plugin — dash.js 插件
│
├── demo/                   浏览器 demo(DASH)
└── tests/                  单元测试 + oracle 测试(解码 YUV 的 MD5)
```

## Demo

**[在线 demo](https://hevcjs.dev/demo/)** — 在浏览器中试用每个插件:

| Demo | 说明 |
|---|---|
| [Decoder](https://hevcjs.dev/demo/) | 原始 WASM 解码器 — 拖一个 .265 文件,逐帧播放 |
| [dash.js](https://hevcjs.dev/demo/dash.html) | 通过 dash.js + WASM 转码播放 HEVC DASH 流 |

每个 demo 都包含一个 **"Force transcoding"** 开关,用于绕过原生 HEVC 检测 — 这在已经支持 HEVC 的浏览器上测试 WASM 流水线时很有用。

### 本地运行

```bash
pnpm install
pnpm build:demo     # 构建 WASM + JS bundle + 复制资源
npx serve demo      # 打开 http://localhost:3000
```

## 贡献者

感谢以下人员([emoji 含义](https://allcontributors.org/docs/en/emoji-key)):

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

## 许可证

MIT — 详见 [LICENSE](LICENSE)。hevc.js 由 Lion informatique et Développement(LID)开发和维护。

HEVC/H.265 可能涉及由 Access Advance 等专利池管理的专利。本软件是一个独立实现,不包含也不授予任何专利许可。用户有责任在其所在司法管辖区和使用场景下评估专利义务。

媒体样本使用 [Big Buck Bunny](https://peach.blender.org/)(CC-BY 3.0,Blender Foundation)。完整归属说明请参见 [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)。
