/**
 * H264Encoder — Wraps WebCodecs VideoEncoder to transcode YUV frames to H.264.
 *
 * Pipeline: decoded frame (YUV planes) → VideoFrame(I420) → VideoEncoder → EncodedVideoChunk
 */

import type { DecodedFrame, HEVCFrame } from "./types.js";
import { toI420 } from "./i420.js";
import { log } from "./log.js";

export interface H264EncoderConfig {
  width: number;
  height: number;
  fps?: number;
  bitrate?: number;
}

/** Latency mode an encoder ended up configured with. */
export type LatencyMode = (typeof LATENCY_MODES)[number];

export interface EncodedChunk {
  data: Uint8Array;
  timestamp: number;
  duration: number;
  isKeyframe: boolean;
}

/**
 * Pick an appropriate H.264 codec string based on resolution.
 * Baseline L3.1 caps at 720p — higher resolutions need higher levels.
 */
function pickH264Codec(w: number, h: number): string {
  const pixels = w * h;
  if (pixels > 2073600) return "avc1.640033"; // > 1080p → High 5.1 (4K)
  if (pixels > 921600)  return "avc1.64002a"; // > 720p  → High 4.2 (1080p)
  return "avc1.640028";                        // ≤ 720p  → High 4.0
}

/**
 * Tried in this order, and the two configs differ by `latencyMode` alone.
 * `quality` comes first (#442). Measured on an Apple M4 Pro, 2026-12-22, 120
 * frames of the BBB demo streams per run, clean and with luma noise: Chrome
 * 159 and Safari 27.2 dropped frames silently in `realtime` at low bitrates
 * (Safari from 3 Mbit/s at 1080p), and never in `quality`, which encoded as
 * fast or faster. `realtime` stays as the fallback for a backend that refuses
 * `quality`. iOS, Windows and Android are not measured.
 *
 * Why trying has to be asynchronous. Measured in a worker with the config
 * `buildEncoderConfig()` produces, at 720p, 1080p and 4K alike, on an Apple
 * M4 Pro / macOS 27.2.1, 2026-11-14:
 *
 * - Chrome 157 encodes in both modes.
 * - Zen 1.24.1b (Gecko 159) refuses `realtime` *asynchronously*:
 *   `isConfigSupported()` answers `true`, `configure()` does not throw, the
 *   state is `configured` — and then the encoder closes, the `error` callback
 *   receives `EncodingError: The given encoding is not supported.`, and no
 *   chunk ever comes out. An empty `flush()` right after `configure()` is
 *   what sees it: it rejects for the refused mode and resolves for the
 *   viable one, without encoding a frame. #406, reported in #399 by @uplg,
 *   who measured the same on an M1 Max and on Playwright's Firefox 159.
 *
 * So no synchronous check can choose the mode — `validateLatencyModes()`
 * does, and the constructor skips what it refused. A user-agent test could
 * not stand in for it either: the Zen measured reports `Firefox/159.0`, a
 * string that names no fork, so it cannot be told apart from the Gecko
 * builds nobody here has measured.
 */
const LATENCY_MODES = ["quality", "realtime"] as const;

/** Resolution `checkSupport()` probes when the caller does not know one yet. */
const PROBE_WIDTH = 1280;
const PROBE_HEIGHT = 720;

/**
 * Latency modes this realm's backend refused, and the validation that fills
 * it. Refusal is taken as a property of the backend rather than of the
 * resolution: Gecko refuses `realtime` at 720p, 1080p and 4K alike and
 * Chrome accepts it at all three (#406), so one validation answers for every
 * codec string `pickH264Codec()` can build. A validation at 720p does
 * therefore commit the higher profiles — that is the assumption it rests on,
 * not a measurement of each.
 *
 * Per realm, because the encoder lives in the transcode worker while the
 * plugins' `checkSupport()` runs on the main thread: each realm primes its
 * own memo from its async entry points.
 */
const refusedLatencyModes = new Set<LatencyMode>();
let latencyValidation: Promise<LatencyMode | null> | null = null;

/**
 * Drop the memo. A test seam — the validation is per realm and a realm lasts
 * a whole test file, so a test cannot otherwise validate against a second
 * backend. Deliberately not re-exported from the package's entry point.
 */
export function __resetLatencyValidation(): void {
  refusedLatencyModes.clear();
  latencyValidation = null;
}

/**
 * How long a capability probe may take. An empty flush and
 * isConfigSupported() answer in milliseconds; Safari on an iPhone 16 was seen
 * answering neither, ever, until it was restarted (#454).
 */
const PROBE_TIMEOUT_MS = 5_000;

/**
 * How long flush() may go without the encoder returning a chunk. Not a
 * deadline on the whole flush: a long 4K segment on a slow device legitimately
 * takes seconds, while a stuck encoder returns nothing at all.
 */
const STALL_TIMEOUT_MS = 10_000;

const TIMEOUT_ERROR = "WebCodecsTimeoutError";

function timeoutError(what: string, ms: number): Error {
  const error = new Error(
    `WebCodecs VideoEncoder ${what} did not answer within ${ms / 1000} s; restarting the browser may help`,
  );
  error.name = TIMEOUT_ERROR;
  return error;
}

function isTimeout(error: unknown): boolean {
  return error instanceof Error && error.name === TIMEOUT_ERROR;
}

/** Reject with a timeout error if `promise` has not settled within `ms`. */
async function withDeadline<T>(promise: Promise<T>, ms: number, what: string): Promise<T> {
  // The losing promise may still reject later: handled, so it is not reported
  // as an unhandled rejection.
  promise.catch(() => { /* settled after the deadline */ });
  let timer: ReturnType<typeof setTimeout> | undefined;
  try {
    return await Promise.race([
      promise,
      new Promise<never>((_, reject) => {
        const arm = () => {
          const due = Date.now() + ms;
          timer = setTimeout(() => {
            // Fired well after it was due: the page was suspended, so the
            // probe had no chance to answer. Give it a full delay again.
            if (Date.now() - due > 1_000) arm();
            else reject(timeoutError(what, ms));
          }, ms);
        };
        arm();
      }),
    ]);
  } finally {
    clearTimeout(timer);
  }
}

function describeError(error: unknown): string {
  return error instanceof Error ? `${error.name}: ${error.message}` : String(error);
}

/**
 * Does this configuration actually encode? `configure()` returning is not an
 * answer (see LATENCY_MODES); the empty `flush()` is, and it costs no frame.
 *
 * Everything but a timeout is caught. A timeout says nothing about the mode,
 * only that WebCodecs is not answering, so it ends the whole validation
 * instead of counting as a refusal.
 */
async function probeLatencyMode(config: VideoEncoderConfig): Promise<boolean> {
  let callbackError: Error | null = null;
  let encoder: VideoEncoder | null = null;
  try {
    encoder = new VideoEncoder({
      output: () => { /* nothing is encoded here */ },
      error: (e) => { callbackError = e as Error; },
    });
    encoder.configure(config);
    await withDeadline(encoder.flush(), PROBE_TIMEOUT_MS, "flush()");
    return encoder.state === "configured" && callbackError === null;
  } catch (error) {
    if (isTimeout(error)) throw error;
    return false;
  } finally {
    // The probe encoder is a throwaway either way; a refusal may have closed
    // it already.
    try { encoder?.close(); } catch { /* already closed */ }
  }
}

/**
 * The single description of this encoder. `checkSupport()` and `configure()`
 * both go through it, so the probe can no longer answer for a configuration
 * the encoder never uses — which is what let the plugins report encoding as
 * available and then throw on the first segment (#380).
 */
function buildEncoderConfig(
  width: number,
  height: number,
  fps: number,
  bitrate: number | undefined,
  latencyMode: (typeof LATENCY_MODES)[number],
): VideoEncoderConfig {
  return {
    codec: pickH264Codec(width, height),
    width,
    height,
    bitrate: bitrate ?? width * height * fps * 0.1, // ~0.1 bpp
    framerate: fps,
    hardwareAcceleration: "no-preference",
    latencyMode,
    avc: { format: "avc" },
  };
}

/**
 * Copy a WebCodecs decoder description into a standalone Uint8Array. The
 * supplied value may be an ArrayBuffer or a view into a larger buffer.
 */
function copyDescription(desc: AllowSharedBufferSource): Uint8Array | null {
  if (desc instanceof ArrayBuffer) return new Uint8Array(desc.slice(0));
  if (ArrayBuffer.isView(desc)) {
    const view = desc as ArrayBufferView;
    const out = new Uint8Array(view.byteLength);
    out.set(new Uint8Array(view.buffer, view.byteOffset, view.byteLength));
    return out;
  }
  return null;
}

function bytesEqual(a: Uint8Array, b: Uint8Array): boolean {
  if (a.byteLength !== b.byteLength) return false;
  for (let i = 0; i < a.byteLength; i++) {
    if (a[i] !== b[i]) return false;
  }
  return true;
}

interface AvcConfig {
  nalLengthSize: number;
  nalUnits: Uint8Array[];
}

/**
 * Read the SPS/PPS NAL units out of an AVCDecoderConfigurationRecord (the
 * `metadata.decoderConfig.description` WebCodecs hands out). Returns null for
 * anything that is not a well-formed avcC record.
 */
function parseAvcConfig(desc: Uint8Array): AvcConfig | null {
  if (desc.byteLength < 7 || desc[0] !== 1) return null;
  const nalLengthSize = (desc[4]! & 0x03) + 1;
  const nalUnits: Uint8Array[] = [];
  let offset = 5;

  const readUnits = (count: number): boolean => {
    for (let i = 0; i < count; i++) {
      if (offset + 2 > desc.byteLength) return false;
      const length = (desc[offset]! << 8) | desc[offset + 1]!;
      offset += 2;
      if (length === 0 || offset + length > desc.byteLength) return false;
      nalUnits.push(desc.subarray(offset, offset + length));
      offset += length;
    }
    return true;
  };

  const numSps = desc[offset++]! & 0x1f;
  if (!readUnits(numSps)) return null;
  if (offset >= desc.byteLength) return null;
  const numPps = desc[offset++]!;
  if (!readUnits(numPps)) return null;
  return nalUnits.length > 0 ? { nalLengthSize, nalUnits } : null;
}

/**
 * Prepend parameter-set NAL units to an AVC sample, using the sample's
 * length-prefix size, so a decoder picks up the new SPS/PPS before the slice
 * that references them.
 */
function prependParameterSets(data: Uint8Array, config: AvcConfig): Uint8Array {
  const { nalLengthSize, nalUnits } = config;
  const prefixBytes = nalUnits.reduce((sum, n) => sum + nalLengthSize + n.byteLength, 0);
  const out = new Uint8Array(prefixBytes + data.byteLength);
  let offset = 0;
  for (const nal of nalUnits) {
    let len = nal.byteLength;
    for (let i = nalLengthSize - 1; i >= 0; i--) {
      out[offset + i] = len & 0xff;
      len = Math.floor(len / 256);
    }
    offset += nalLengthSize;
    out.set(nal, offset);
    offset += nal.byteLength;
  }
  out.set(data, offset);
  return out;
}

export class H264Encoder {
  private _encoder: VideoEncoder;
  private _width: number;
  private _height: number;
  private _fps: number;
  private _latencyMode: LatencyMode;
  private _codecDescription: Uint8Array | null = null;
  /**
   * Last avcC whose parameter sets the decoder has seen: either in the init
   * segment (the first description) or prepended in-band to a later keyframe.
   */
  private _parameterSetDescription: Uint8Array | null = null;
  /** Set by the encoder's error callback; surfaced by flush() and encode(). */
  private _error: Error | null = null;
  /** When the encoder last returned a chunk, for flush()'s stall check. */
  private _lastOutputAt = 0;

  /** Callback invoked for each encoded chunk */
  onChunk: ((chunk: EncodedChunk) => void) | null = null;

  /** Callback invoked when codec description (avcC) is available */
  onCodecDescription: ((desc: Uint8Array) => void) | null = null;

  constructor(config: H264EncoderConfig) {
    this._width = config.width;
    this._height = config.height;
    this._fps = config.fps ?? 25;

    let chosen: { encoder: VideoEncoder; latencyMode: LatencyMode } | null = null;
    const failures: string[] = [];

    // What validateLatencyModes() refused is not retried: its refusals are
    // the ones a synchronous configure() cannot see.
    for (const latencyMode of LATENCY_MODES.filter((m) => !refusedLatencyModes.has(m))) {
      const encoder = new VideoEncoder({
        output: (chunk, metadata) => this._handleOutput(chunk, metadata),
        // Never throw from here: this runs as a browser task, outside any
        // catchable stack, which is what made #406 a dead stream instead of a
        // fallback. flush() surfaces it.
        error: (e) => { this._error = e as Error; },
      });
      try {
        encoder.configure(
          buildEncoderConfig(this._width, this._height, this._fps, config.bitrate, latencyMode),
        );
        chosen = { encoder, latencyMode };
        break;
      } catch (error) {
        failures.push(`${latencyMode} — ${describeError(error)}`);
        // A refused configure() may leave the encoder unusable, and what its
        // state becomes afterwards is not the same across implementations, so
        // the next attempt gets a fresh one rather than reconfiguring this.
        try { encoder.close(); } catch { /* already closed */ }
      }
    }

    if (!chosen) {
      // Every mode refused: surface it, as this constructor always has. The
      // plugins gate on checkSupport() precisely so they never get here.
      //
      // Every failure is named, not just the last. Whoever hits this is
      // debugging a browser that claims to encode H.264 and does not, and
      // "realtime was refused" alone does not say whether quality was tried.
      throw new Error(
        failures.length > 0
          ? `VideoEncoder.configure() refused every latency mode (${failures.join("; ")})`
          : `Every latency mode was refused by this backend (${[...refusedLatencyModes].join(", ")})`,
      );
    }

    this._encoder = chosen.encoder;
    this._latencyMode = chosen.latencyMode;
  }

  /**
   * The latency mode this encoder actually got. `"realtime"` means `"quality"`
   * was refused by the backend; output format is identical either way.
   */
  get latencyMode(): LatencyMode {
    return this._latencyMode;
  }

  /** Get the H.264 codec string used by this encoder */
  get codec(): string {
    return pickH264Codec(this._width, this._height);
  }

  /** Get the avcC codec description (available after first keyframe) */
  get codecDescription(): Uint8Array | null {
    return this._codecDescription;
  }

  /**
   * Encode a decoded HEVC frame.
   * Builds the I420 buffer (see toI420), creates VideoFrame, encodes.
   */
  encode(frame: HEVCFrame | DecodedFrame, timestampUs: number, keyFrame = false): void {
    if (this._error) {
      throw new Error(
        `VideoEncoder is no longer usable in latencyMode "${this._latencyMode}" (${describeError(this._error)})`,
      );
    }
    const i420 = toI420(frame);

    const videoFrame = new VideoFrame(i420, {
      format: "I420",
      codedWidth: frame.width,
      codedHeight: frame.height,
      timestamp: timestampUs,
      duration: Math.round(1_000_000 / this._fps),
      colorSpace: { primaries: "bt709", transfer: "bt709", matrix: "bt709" },
    });

    this._encoder.encode(videoFrame, { keyFrame });
    videoFrame.close();
  }

  /**
   * Flush the encoder — waits for all pending chunks to be output.
   *
   * Also where an asynchronous failure surfaces. The error callback only
   * records (#406), so this is what turns it into a rejection, on a path
   * every caller already awaits.
   */
  async flush(): Promise<void> {
    // Rejects once the encoder has returned no chunk for STALL_TIMEOUT_MS:
    // a stuck VideoEncoder never resolves flush() nor calls back (#454).
    let timer: ReturnType<typeof setTimeout> | undefined;
    const stalled = new Promise<never>((_, reject) => {
      this._lastOutputAt = Date.now();
      const arm = (delay: number) => {
        const due = Date.now() + delay;
        timer = setTimeout(() => {
          // A timer firing well after it was due means the page was suspended
          // (iOS in the background), and the encoder with it: start over
          // rather than count the suspension as a stall.
          if (Date.now() - due > 1_000) this._lastOutputAt = Date.now();
          const idle = Date.now() - this._lastOutputAt;
          if (idle >= STALL_TIMEOUT_MS) reject(timeoutError("flush()", STALL_TIMEOUT_MS));
          else arm(STALL_TIMEOUT_MS - idle);
        }, delay);
      };
      arm(STALL_TIMEOUT_MS);
    });
    const flushed = this._encoder.flush();
    flushed.catch(() => { /* may settle after a stall */ });
    try {
      await Promise.race([flushed, stalled]);
    } catch (error) {
      if (isTimeout(error)) {
        // encode() refuses from now on, as after an asynchronous failure, and
        // the stuck encoder is released rather than kept until destroy()
        this._error = error as Error;
        try { this._encoder.close(); } catch { /* already closed */ }
        throw error;
      }
      throw new Error(
        `VideoEncoder.flush() failed in latencyMode "${this._latencyMode}": ${describeError(this._error ?? error)}`,
      );
    } finally {
      clearTimeout(timer);
    }
    if (this._error) {
      throw new Error(
        `VideoEncoder failed in latencyMode "${this._latencyMode}": ${describeError(this._error)}`,
      );
    }
  }

  /** Close the encoder and release resources */
  close(): void {
    // flush() may already have closed a stuck encoder, and closing a closed
    // VideoEncoder throws
    if (this._encoder.state !== "closed") this._encoder.close();
  }

  /** Check if VideoEncoder is supported in the current environment */
  static isSupported(): boolean {
    return typeof VideoEncoder !== "undefined";
  }

  /**
   * Async capability probe — answers whether this environment can encode
   * H.264 with the configuration this class builds, by actually configuring
   * an encoder and flushing it empty. `isConfigSupported()` alone cannot
   * answer: it says yes for a mode Gecko then refuses asynchronously (#406).
   *
   * Pass the stream's dimensions when they are known: the codec string
   * depends on resolution, so a probe at the default 720p cannot answer for
   * a 4K encode. Callers that probe before seeing a segment — both plugins
   * do — keep that gap: the fallback changes `latencyMode`, not the codec
   * (#399).
   */
  static async checkSupport(options?: {
    width?: number;
    height?: number;
    fps?: number;
    bitrate?: number;
  }): Promise<boolean> {
    if (typeof VideoEncoder === "undefined") return false;
    if (typeof VideoEncoder.isConfigSupported !== "function") return false;

    try {
      return (await H264Encoder.validateLatencyModes(options)) !== null;
    } catch (error) {
      // A WebCodecs that does not answer cannot transcode: report it as
      // unsupported, so the plugins do not install a pipeline that would hang
      log.warn(describeError(error));
      return false;
    }
  }

  /**
   * Resolve which latency mode this backend really encodes in, and remember
   * it for the realm. Returns the first viable mode, or `null` when none is.
   *
   * Call it from an async path before anything constructs an encoder: the
   * constructor is synchronous and cannot run this check itself, which is
   * exactly how #406 shipped. Repeat calls return the first result — the
   * memo is a promise, so concurrent callers share one validation.
   *
   * Rejects, without remembering it, when a probe gets no answer within 5 s
   * (#454): WebCodecs is then stuck, and the remaining modes are not tried.
   */
  static async validateLatencyModes(options?: {
    width?: number;
    height?: number;
    fps?: number;
    bitrate?: number;
  }): Promise<LatencyMode | null> {
    if (typeof VideoEncoder === "undefined") return null;

    latencyValidation ??= (async () => {
      const width = options?.width ?? PROBE_WIDTH;
      const height = options?.height ?? PROBE_HEIGHT;
      const fps = options?.fps ?? 25;

      for (const latencyMode of LATENCY_MODES) {
        const config = buildEncoderConfig(width, height, fps, options?.bitrate, latencyMode);

        if (typeof VideoEncoder.isConfigSupported === "function") {
          try {
            const result = await withDeadline(
              VideoEncoder.isConfigSupported(config), PROBE_TIMEOUT_MS, "isConfigSupported()",
            );
            if (result.supported !== true) {
              refusedLatencyModes.add(latencyMode);
              continue;
            }
          } catch (error) {
            if (isTimeout(error)) throw error;
            // Malformed-config rejections land here; let the real configure()
            // answer rather than concluding from this.
          }
        }

        if (await probeLatencyMode(config)) return latencyMode;
        refusedLatencyModes.add(latencyMode);
      }
      return null;
    })().catch((error: unknown) => {
      // Not remembered: a timeout says WebCodecs was not answering then, and a
      // later call (after a browser restart, say) may get an answer
      latencyValidation = null;
      throw error;
    });

    return latencyValidation;
  }

  private _handleOutput(chunk: EncodedVideoChunk, metadata?: EncodedVideoChunkMetadata): void {
    this._lastOutputAt = Date.now();
    // Capture codec description (avcC) from first chunk with decoderConfig.
    // It becomes the avcC of the init segment; later descriptions are handled
    // in-band below.
    const description = metadata?.decoderConfig?.description;
    const desc = description ? copyDescription(description) : null;
    if (desc && !this._codecDescription) {
      this._codecDescription = desc;
      this._parameterSetDescription = desc;
      this.onCodecDescription?.(this._codecDescription);
    }

    // Extract chunk data
    let data: Uint8Array = new Uint8Array(chunk.byteLength);
    chunk.copyTo(data);

    // Some backends (Chromium's OpenH264 wrapper, for one) emit a fresh
    // SPS/PPS with a new PPS id on every forced keyframe: the first one is
    // captured in the init segment's avcC, but the decoder never sees the
    // later parameter sets, so its next IDR fails with "non-existing PPS
    // referenced". Carry those parameter sets in-band ahead of the slice.
    if (
      desc && chunk.type === "key" && this._codecDescription &&
      this._parameterSetDescription && !bytesEqual(desc, this._parameterSetDescription)
    ) {
      const config = parseAvcConfig(desc);
      if (config) {
        data = prependParameterSets(data, config);
        this._parameterSetDescription = desc;
      }
    }

    const encoded: EncodedChunk = {
      data,
      timestamp: chunk.timestamp,
      duration: chunk.duration ?? Math.round(1_000_000 / this._fps),
      isKeyframe: chunk.type === "key",
    };

    this.onChunk?.(encoded);
  }
}
