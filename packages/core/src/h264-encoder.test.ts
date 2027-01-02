import { afterEach, describe, expect, it, vi } from "vitest";
import { H264Encoder, __resetLatencyValidation } from "./h264-encoder.js";

// Node has no VideoEncoder: every test stubs the one it needs.
afterEach(() => {
  vi.unstubAllGlobals();
  vi.restoreAllMocks();
  // The validation memo lives in the module, so it would leak into the next
  // test — a realm lasts the whole file.
  __resetLatencyValidation();
});

type Mode = "realtime" | "quality" | undefined;

/**
 * Minimal VideoEncoder stand-in. `refuse` names the latency modes whose
 * configure() throws NotSupportedError, which is how a backend that does not
 * take a mode reports it synchronously. `asyncRefuse` names the modes refused
 * the way Gecko does it (#406): isConfigSupported() says yes, configure()
 * takes it, and the refusal only arrives through the error callback, with
 * flush() rejecting and the encoder closed. Every config it is handed is
 * recorded, so a test can compare what was probed against what was
 * configured.
 */
function fakeVideoEncoder(refuse: Mode[] = [], asyncRefuse: Mode[] = []) {
  const configured: VideoEncoderConfig[] = [];
  const probed: VideoEncoderConfig[] = [];
  const closed: number[] = [];
  let instances = 0;

  class FakeVideoEncoder {
    state = "unconfigured";
    private _id: number;
    private _mode: Mode;
    private _onError: (e: Error) => void;
    constructor(init: VideoEncoderInit) {
      this._id = instances++;
      this._onError = init.error as unknown as (e: Error) => void;
    }
    configure(config: VideoEncoderConfig): void {
      configured.push(config);
      this._mode = config.latencyMode;
      if (refuse.includes(config.latencyMode)) {
        const error = new Error("The given encoding is not supported");
        error.name = "NotSupportedError";
        throw error;
      }
      this.state = "configured";
    }
    encode(): void {}
    flush(): Promise<void> {
      if (asyncRefuse.includes(this._mode)) {
        const error = new Error("The given encoding is not supported.");
        error.name = "EncodingError";
        // Order as measured: the callback fires, the encoder is closed, and
        // the pending flush rejects.
        this._onError(error);
        this.state = "closed";
        return Promise.reject(error);
      }
      return Promise.resolve();
    }
    close(): void {
      closed.push(this._id);
      this.state = "closed";
    }
    static isConfigSupported(config: VideoEncoderConfig) {
      probed.push(config);
      return Promise.resolve({ supported: !refuse.includes(config.latencyMode), config });
    }
  }

  vi.stubGlobal("VideoEncoder", FakeVideoEncoder);
  return { configured, probed, closed };
}

describe("H264Encoder.checkSupport", () => {
  it("returns false when VideoEncoder is missing", async () => {
    expect(await H264Encoder.checkSupport()).toBe(false);
  });

  it("returns false when isConfigSupported is missing", async () => {
    vi.stubGlobal("VideoEncoder", class {});
    expect(await H264Encoder.checkSupport()).toBe(false);
  });

  it("probes the configuration the encoder actually uses, not another one", async () => {
    const fake = fakeVideoEncoder();
    expect(await H264Encoder.checkSupport()).toBe(true);

    // The defect behind #380: the probe used to fix codec, resolution and
    // hardwareAcceleration, and to omit latencyMode and avc entirely.
    const [probe] = fake.probed;
    expect(probe).toMatchObject({
      codec: "avc1.640028",
      hardwareAcceleration: "no-preference",
      latencyMode: "quality",
      avc: { format: "avc" },
    });

    new H264Encoder({ width: probe!.width, height: probe!.height, fps: probe!.framerate });
    expect(fake.configured[fake.configured.length - 1]).toEqual(probe);
  });

  it("accepts a backend that only takes realtime, after quality is refused", async () => {
    const fake = fakeVideoEncoder(["quality"]);
    expect(await H264Encoder.checkSupport()).toBe(true);
    expect(fake.probed.map(c => c.latencyMode)).toEqual(["quality", "realtime"]);
  });

  it("returns false when no latency mode is supported", async () => {
    const fake = fakeVideoEncoder(["realtime", "quality"]);
    expect(await H264Encoder.checkSupport()).toBe(false);
    expect(fake.probed).toHaveLength(2);
  });

  it("probes the caller's resolution when given one, since the codec depends on it", async () => {
    const fake = fakeVideoEncoder();
    await H264Encoder.checkSupport({ width: 3840, height: 2160 });
    expect(fake.probed[0]).toMatchObject({ codec: "avc1.640033", width: 3840, height: 2160 });
  });
});

describe("H264Encoder constructor", () => {
  // #442: realtime drops frames silently on Chrome and Safari macOS at low
  // bitrates, quality did not and was as fast, so quality comes first.
  it("configures quality when the backend takes it", () => {
    const fake = fakeVideoEncoder();
    const encoder = new H264Encoder({ width: 1280, height: 720 });
    expect(encoder.latencyMode).toBe("quality");
    expect(fake.configured).toHaveLength(1);
  });

  it("falls back to realtime instead of throwing when quality is refused", () => {
    const fake = fakeVideoEncoder(["quality"]);
    const encoder = new H264Encoder({ width: 1280, height: 720 });

    expect(encoder.latencyMode).toBe("realtime");
    expect(fake.configured.map(c => c.latencyMode)).toEqual(["quality", "realtime"]);
    // Same configuration both times, latency mode apart: the fallback must not
    // quietly change the output format.
    const [first, second] = fake.configured;
    expect({ ...first, latencyMode: undefined }).toEqual({ ...second, latencyMode: undefined });
    // The refused encoder is discarded rather than reconfigured.
    expect(fake.closed).toEqual([0]);
  });

  it("surfaces every refusal, not just the last one", () => {
    fakeVideoEncoder(["realtime", "quality"]);
    // Whoever reads this error is debugging a browser that claims to encode
    // H.264 and does not; knowing quality was tried too is the useful part.
    let message = "";
    try {
      new H264Encoder({ width: 1280, height: 720 });
    } catch (error) {
      message = (error as Error).message;
    }
    expect(message).toMatch(/realtime/);
    expect(message).toMatch(/quality/);
    expect(message).toMatch(/not supported/i);
  });

  it("picks the codec from the resolution it is given", () => {
    const fake = fakeVideoEncoder();
    new H264Encoder({ width: 1920, height: 1080 });
    expect(fake.configured[0]).toMatchObject({ codec: "avc1.64002a", width: 1920, height: 1080 });
  });
});

describe("H264Encoder.validateLatencyModes", () => {
  it("rejects a mode the backend only refuses asynchronously", async () => {
    // The defect of #406: isConfigSupported() and configure() both accept the
    // mode, and the encoder dies a few milliseconds later.
    const fake = fakeVideoEncoder([], ["quality"]);
    expect(await H264Encoder.validateLatencyModes()).toBe("realtime");
    expect(fake.probed.map(c => c.latencyMode)).toEqual(["quality", "realtime"]);
    expect(fake.configured.map(c => c.latencyMode)).toEqual(["quality", "realtime"]);
  });

  it("never reaches realtime on a backend that refuses it, as Gecko does (#406)", async () => {
    const fake = fakeVideoEncoder([], ["realtime"]);
    expect(await H264Encoder.validateLatencyModes()).toBe("quality");
    expect(fake.probed.map(c => c.latencyMode)).toEqual(["quality"]);
  });

  it("keeps quality on a backend that encodes in it", async () => {
    fakeVideoEncoder();
    expect(await H264Encoder.validateLatencyModes()).toBe("quality");
  });

  it("returns null when every mode is refused asynchronously", async () => {
    fakeVideoEncoder([], ["realtime", "quality"]);
    expect(await H264Encoder.validateLatencyModes()).toBeNull();
    expect(await H264Encoder.checkSupport()).toBe(false);
  });

  it("validates once per realm, however many callers ask", async () => {
    const fake = fakeVideoEncoder([], ["quality"]);
    const [a, b] = await Promise.all([
      H264Encoder.validateLatencyModes(),
      H264Encoder.validateLatencyModes(),
    ]);
    expect([a, b]).toEqual(["realtime", "realtime"]);
    await H264Encoder.validateLatencyModes();
    expect(fake.probed).toHaveLength(2);
  });

  it("makes the constructor skip the mode it refused", async () => {
    const fake = fakeVideoEncoder([], ["quality"]);
    await H264Encoder.validateLatencyModes({ width: 1280, height: 720 });
    const before = fake.configured.length;

    const encoder = new H264Encoder({ width: 1280, height: 720 });

    expect(encoder.latencyMode).toBe("realtime");
    // Not even tried: a synchronous configure() cannot tell this mode apart
    // from a working one.
    expect(fake.configured.slice(before).map(c => c.latencyMode)).toEqual(["realtime"]);
  });

  it("names both modes when validation left none", async () => {
    fakeVideoEncoder([], ["realtime", "quality"]);
    await H264Encoder.validateLatencyModes();
    expect(() => new H264Encoder({ width: 1280, height: 720 })).toThrow(/quality.*realtime/);
  });
});

describe("H264Encoder asynchronous failure", () => {
  // Without validation — a realm that was never primed — the encoder still has
  // to fail where a caller can catch it, instead of throwing from a browser
  // task as it did before #406.
  it("rejects from flush() instead of throwing from the error callback", async () => {
    fakeVideoEncoder([], ["quality"]);
    const encoder = new H264Encoder({ width: 1280, height: 720 });
    expect(encoder.latencyMode).toBe("quality");

    await expect(encoder.flush()).rejects.toThrow(/EncodingError.*not supported/);
    await expect(encoder.flush()).rejects.toThrow(/quality/);
  });

  it("refuses to encode once the encoder has failed", async () => {
    fakeVideoEncoder([], ["quality"]);
    const encoder = new H264Encoder({ width: 1280, height: 720 });
    await expect(encoder.flush()).rejects.toThrow();

    expect(() => encoder.encode({ width: 1280, height: 720 } as never, 0, true))
      .toThrow(/no longer usable/);
  });
});

describe("H264Encoder WebCodecs deadlines (#454)", () => {
  // A VideoEncoder that never answers: Safari on an iPhone 16 was seen in this
  // state until restarted. `hang` picks what never settles; `chunkEveryMs`
  // makes flush() emit a chunk at that period, for `flushMs`, before resolving.
  function stuckVideoEncoder(opts: {
    hang: Array<"isConfigSupported" | "flush">;
    chunkEveryMs?: number;
    flushMs?: number;
  }) {
    const probed: VideoEncoderConfig[] = [];
    class StuckVideoEncoder {
      state = "unconfigured";
      private _output: (chunk: unknown) => void;
      constructor(init: VideoEncoderInit) {
        this._output = init.output as unknown as (chunk: unknown) => void;
      }
      configure(): void { this.state = "configured"; }
      encode(): void {}
      flush(): Promise<void> {
        if (opts.hang.includes("flush") && !opts.chunkEveryMs) return new Promise(() => {});
        if (!opts.chunkEveryMs) return Promise.resolve();
        return new Promise((resolve) => {
          const chunk = {
            byteLength: 1, timestamp: 0, duration: 40_000, type: "delta",
            copyTo: () => {},
          };
          const timer = setInterval(() => this._output(chunk), opts.chunkEveryMs);
          setTimeout(() => { clearInterval(timer); resolve(); }, opts.flushMs);
        });
      }
      close(): void { this.state = "closed"; }
      static isConfigSupported(config: VideoEncoderConfig) {
        probed.push(config);
        if (opts.hang.includes("isConfigSupported")) return new Promise(() => {});
        return Promise.resolve({ supported: true, config });
      }
    }
    vi.stubGlobal("VideoEncoder", StuckVideoEncoder);
    return { probed };
  }

  afterEach(() => { vi.useRealTimers(); });

  it("rejects a validation whose isConfigSupported() never answers, without trying the next mode", async () => {
    vi.useFakeTimers();
    const { probed } = stuckVideoEncoder({ hang: ["isConfigSupported"] });
    const validation = H264Encoder.validateLatencyModes();
    const assertion = expect(validation).rejects.toThrow(/did not answer within 5 s.*restarting the browser/);
    await vi.advanceTimersByTimeAsync(5_000);
    await assertion;
    // One mode probed: a timeout is not a refusal, so it does not fall through
    expect(probed).toHaveLength(1);
  });

  it("rejects a validation whose empty flush() never answers", async () => {
    vi.useFakeTimers();
    stuckVideoEncoder({ hang: ["flush"] });
    const validation = H264Encoder.validateLatencyModes();
    const assertion = expect(validation).rejects.toMatchObject({ name: "WebCodecsTimeoutError" });
    await vi.advanceTimersByTimeAsync(5_000);
    await assertion;
  });

  it("does not remember a timed-out validation", async () => {
    vi.useFakeTimers();
    stuckVideoEncoder({ hang: ["isConfigSupported"] });
    const first = H264Encoder.validateLatencyModes();
    const assertion = expect(first).rejects.toThrow();
    await vi.advanceTimersByTimeAsync(5_000);
    await assertion;

    // WebCodecs answers again, as after a browser restart
    stuckVideoEncoder({ hang: [] });
    await expect(H264Encoder.validateLatencyModes()).resolves.toBe("quality");
  });

  it("reports a stuck WebCodecs as unsupported from checkSupport()", async () => {
    vi.useFakeTimers();
    vi.spyOn(console, "warn").mockImplementation(() => {});
    stuckVideoEncoder({ hang: ["isConfigSupported"] });
    const support = H264Encoder.checkSupport();
    await vi.advanceTimersByTimeAsync(5_000);
    expect(await support).toBe(false);
  });

  it("rejects a flush() that gets no chunk for 10 s, and refuses to encode afterwards", async () => {
    vi.useFakeTimers();
    stuckVideoEncoder({ hang: ["flush"] });
    const encoder = new H264Encoder({ width: 1280, height: 720 });
    const flush = encoder.flush();
    const assertion = expect(flush).rejects.toThrow(/flush\(\) did not answer within 10 s/);
    await vi.advanceTimersByTimeAsync(9_999);
    await vi.advanceTimersByTimeAsync(1);
    await assertion;
    expect(() => encoder.encode({ width: 1280, height: 720 } as never, 0, true))
      .toThrow(/no longer usable/);
  });

  it("lets a long flush() run while chunks keep coming", async () => {
    vi.useFakeTimers();
    // 30 s of encoding, a chunk every 3 s: slow, not stuck
    stuckVideoEncoder({ hang: [], chunkEveryMs: 3_000, flushMs: 30_000 });
    const encoder = new H264Encoder({ width: 3840, height: 2160 });
    let chunks = 0;
    encoder.onChunk = () => { chunks++; };
    const flush = encoder.flush();
    await vi.advanceTimersByTimeAsync(30_000);
    await expect(flush).resolves.toBeUndefined();
    expect(chunks).toBeGreaterThanOrEqual(9);
  });
});

describe("H264Encoder stall check and page suspension (#454)", () => {
  afterEach(() => { vi.useRealTimers(); });

  it("does not time a probe out across a page suspension", async () => {
    vi.useFakeTimers();
    let answer: (r: unknown) => void = () => {};
    class SlowVideoEncoder {
      state = "unconfigured";
      configure(): void { this.state = "configured"; }
      flush(): Promise<void> { return Promise.resolve(); }
      close(): void { this.state = "closed"; }
      static isConfigSupported(config: VideoEncoderConfig) {
        return new Promise((r) => { answer = () => r({ supported: true, config }); });
      }
    }
    vi.stubGlobal("VideoEncoder", SlowVideoEncoder);
    const validation = H264Encoder.validateLatencyModes();
    // The page sleeps 60 s: the probe timer fires late
    vi.setSystemTime(Date.now() + 60_000);
    await vi.advanceTimersByTimeAsync(5_000);
    answer(undefined);
    await expect(validation).resolves.toBe("quality");
  });

  it("does not count a suspended page as a stall", async () => {
    vi.useFakeTimers();
    let resolveFlush: () => void = () => {};
    class SlowVideoEncoder {
      state = "unconfigured";
      configure(): void { this.state = "configured"; }
      flush(): Promise<void> { return new Promise((r) => { resolveFlush = r; }); }
      close(): void { this.state = "closed"; }
    }
    vi.stubGlobal("VideoEncoder", SlowVideoEncoder);
    const encoder = new H264Encoder({ width: 1280, height: 720 });
    const flush = encoder.flush();
    // The page sleeps 60 s: the clock jumps, the stall timer fires late
    vi.setSystemTime(Date.now() + 60_000);
    await vi.advanceTimersByTimeAsync(10_000);
    // Back in the foreground, the encoder answers
    resolveFlush();
    await expect(flush).resolves.toBeUndefined();
  });

  it("closes a stuck encoder once, and close() afterwards does not throw", async () => {
    vi.useFakeTimers();
    let closes = 0;
    class StuckVideoEncoder {
      state = "unconfigured";
      configure(): void { this.state = "configured"; }
      flush(): Promise<void> { return new Promise(() => {}); }
      close(): void {
        if (this.state === "closed") throw new DOMException("closed", "InvalidStateError");
        closes++;
        this.state = "closed";
      }
    }
    vi.stubGlobal("VideoEncoder", StuckVideoEncoder);
    const encoder = new H264Encoder({ width: 1280, height: 720 });
    const assertion = expect(encoder.flush()).rejects.toMatchObject({ name: "WebCodecsTimeoutError" });
    await vi.advanceTimersByTimeAsync(10_000);
    await assertion;
    expect(() => encoder.close()).not.toThrow();
    expect(closes).toBe(1);
  });
});

describe("H264Encoder in-band parameter sets for changing decoderConfig", () => {
  function avcDescription(sps: number[], pps: number[]): Uint8Array {
    const out = [
      1, 0x42, 0x00, 0x1f, 0xff, 0xe1,
      (sps.length >> 8) & 0xff, sps.length & 0xff, ...sps,
      1,
      (pps.length >> 8) & 0xff, pps.length & 0xff, ...pps,
    ];
    return new Uint8Array(out);
  }

  function captureEncodedOutput() {
    let output: (chunk: EncodedVideoChunk, metadata?: EncodedVideoChunkMetadata) => void =
      () => { /* not configured yet */ };
    class FakeVideoEncoder {
      state = "unconfigured";
      constructor(init: VideoEncoderInit) {
        output = init.output as unknown as typeof output;
      }
      configure(): void { this.state = "configured"; }
      encode(): void {}
      flush(): Promise<void> { return Promise.resolve(); }
      close(): void { this.state = "closed"; }
      static isConfigSupported(config: VideoEncoderConfig) {
        return Promise.resolve({ supported: true, config });
      }
    }
    vi.stubGlobal("VideoEncoder", FakeVideoEncoder);
    const emit = (
      bytes: number[],
      type: "key" | "delta",
      timestamp: number,
      description?: Uint8Array,
    ) => {
      const data = new Uint8Array(bytes);
      const chunk = {
        type,
        timestamp,
        duration: 66_667,
        byteLength: data.byteLength,
        copyTo(dest: Uint8Array) { dest.set(data); },
      } as unknown as EncodedVideoChunk;
      const metadata = description
        ? { decoderConfig: { description } } as unknown as EncodedVideoChunkMetadata
        : undefined;
      output(chunk, metadata);
    };
    return { emit };
  }

  it("keeps the first description for the init segment and leaves the first keyframe unchanged", () => {
    const { emit } = captureEncodedOutput();
    const encoder = new H264Encoder({ width: 1280, height: 720 });
    const first = avcDescription([0x67, 0x42, 0xc0, 0x1f], [0x68, 0xce, 0x3c, 0x80]);
    let descriptions = 0;
    encoder.onCodecDescription = () => { descriptions++; };
    const chunks: Uint8Array[] = [];
    encoder.onChunk = (chunk) => { chunks.push(chunk.data); };

    const sample = [0, 0, 0, 3, 0x65, 0xb8, 0x00];
    emit(sample, "key", 0, first);

    expect(encoder.codecDescription).toEqual(first);
    expect(descriptions).toBe(1);
    expect(chunks).toEqual([new Uint8Array(sample)]);
  });

  it("prepends a new SPS/PPS ahead of a later keyframe using the AVC length-prefix size", () => {
    const { emit } = captureEncodedOutput();
    const encoder = new H264Encoder({ width: 1280, height: 720 });
    const first = avcDescription([0x67, 0x42, 0xc0, 0x1f], [0x68, 0xce, 0x3c, 0x80]);
    const sps1 = [0x67, 0x42, 0xc0, 0x1f, 0xaa];
    const pps1 = [0x68, 0x48, 0xe3, 0xc8];
    const second = avcDescription(sps1, pps1);
    let descriptions = 0;
    encoder.onCodecDescription = () => { descriptions++; };
    const chunks: Uint8Array[] = [];
    encoder.onChunk = (chunk) => { chunks.push(chunk.data); };

    emit([0, 0, 0, 3, 0x65, 0xb8, 0x00], "key", 0, first);
    const sample2 = [0, 0, 0, 3, 0x65, 0xb4, 0x01];
    emit(sample2, "key", 2_000_000, second);

    const expected = new Uint8Array([
      0, 0, 0, sps1.length, ...sps1,
      0, 0, 0, pps1.length, ...pps1,
      ...sample2,
    ]);
    expect(chunks[1]).toEqual(expected);
    // The init segment still uses the first avcC, and the callback is not re-fired.
    expect(encoder.codecDescription).toEqual(first);
    expect(descriptions).toBe(1);
  });

  it("does not repeat parameter sets when a keyframe carries the same description", () => {
    const { emit } = captureEncodedOutput();
    const encoder = new H264Encoder({ width: 1280, height: 720 });
    const first = avcDescription([0x67, 0x42, 0xc0, 0x1f], [0x68, 0xce, 0x3c, 0x80]);
    const chunks: Uint8Array[] = [];
    encoder.onChunk = (chunk) => { chunks.push(chunk.data); };

    emit([0, 0, 0, 3, 0x65, 0xb8, 0x00], "key", 0, first);
    emit([0, 0, 0, 3, 0x61, 0xd0, 0x01], "delta", 66_667);
    emit([0, 0, 0, 3, 0x65, 0xb8, 0x00], "key", 2_000_000, first);

    expect(chunks[2]).toEqual(new Uint8Array([0, 0, 0, 3, 0x65, 0xb8, 0x00]));
  });

  it("defers a description seen on a delta chunk until the next keyframe", () => {
    const { emit } = captureEncodedOutput();
    const encoder = new H264Encoder({ width: 1280, height: 720 });
    const first = avcDescription([0x67, 0x42, 0xc0, 0x1f], [0x68, 0xce, 0x3c, 0x80]);
    const sps1 = [0x67, 0x42, 0xc0, 0x1f, 0xaa];
    const pps1 = [0x68, 0x48, 0xe3, 0xc8];
    const second = avcDescription(sps1, pps1);
    const chunks: Uint8Array[] = [];
    encoder.onChunk = (chunk) => { chunks.push(chunk.data); };

    emit([0, 0, 0, 3, 0x65, 0xb8, 0x00], "key", 0, first);
    emit([0, 0, 0, 3, 0x61, 0xd0, 0x01], "delta", 2_000_000, second);
    emit([0, 0, 0, 3, 0x65, 0xb4, 0x01], "key", 4_000_000, second);

    expect(chunks[1]).toEqual(new Uint8Array([0, 0, 0, 3, 0x61, 0xd0, 0x01]));
    expect(chunks[2]).toEqual(new Uint8Array([
      0, 0, 0, sps1.length, ...sps1,
      0, 0, 0, pps1.length, ...pps1,
      0, 0, 0, 3, 0x65, 0xb4, 0x01,
    ]));
  });

  it("copies a description that is a view into a larger buffer", () => {
    const { emit } = captureEncodedOutput();
    const encoder = new H264Encoder({ width: 1280, height: 720 });
    const first = avcDescription([0x67, 0x42, 0xc0, 0x1f], [0x68, 0xce, 0x3c, 0x80]);
    const padded = new Uint8Array(first.byteLength + 8);
    padded.set(first, 4);
    const view = new Uint8Array(padded.buffer, 4, first.byteLength);
    emit([0, 0, 0, 3, 0x65, 0xb8, 0x00], "key", 0, view);
    expect(encoder.codecDescription).toEqual(first);
  });

  it("ignores a malformed later description without dropping the chunk", () => {
    const { emit } = captureEncodedOutput();
    const encoder = new H264Encoder({ width: 1280, height: 720 });
    const first = avcDescription([0x67, 0x42, 0xc0, 0x1f], [0x68, 0xce, 0x3c, 0x80]);
    const chunks: Uint8Array[] = [];
    encoder.onChunk = (chunk) => { chunks.push(chunk.data); };

    emit([0, 0, 0, 3, 0x65, 0xb8, 0x00], "key", 0, first);
    const bad = new Uint8Array([1, 0x42, 0, 0x1f, 0xff, 0xe1, 0xff, 0xff]);
    emit([0, 0, 0, 3, 0x65, 0xb4, 0x01], "key", 2_000_000, bad);

    expect(chunks[1]).toEqual(new Uint8Array([0, 0, 0, 3, 0x65, 0xb4, 0x01]));
  });
});
