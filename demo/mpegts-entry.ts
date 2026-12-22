/**
 * Demo entry point — HEVC over MPEG-TS and FLV through mpegts.js (#395).
 * Bundled by esbuild into mpegts-bundle.js for the demo page.
 *
 * mpegts.js needs no plugin: it feeds a main-thread MediaSource by default,
 * where the core's MSE intercept sees its addSourceBuffer() call. In a real
 * project with a bundler you'd just:
 *   import { installMSEIntercept } from '@hevcjs/core';
 */
import {
  H264Encoder,
  installMSEIntercept,
  uninstallMSEIntercept,
  subscribeSegmentStat,
} from "../packages/core/src/index.js";
import type { MSEInterceptConfig, SegmentPerfStat } from "../packages/core/src/index.js";

// Re-export for the demo HTML
export { H264Encoder, installMSEIntercept, uninstallMSEIntercept, subscribeSegmentStat };
export type { MSEInterceptConfig, SegmentPerfStat };
