/**
 * The plugin decoding in the worker embedded at build time, end to end through
 * Mediabunny under Node: the same stand-in as worker.test.ts, with the build
 * time constant set by hand. Its own module, since registration is module-wide
 * and first-wins.
 */
import { afterAll, beforeAll, describe, expect, it } from "vitest";
import { createDecodeWorkerHandler } from "./decode-worker.js";
import { registerHevcDecoder } from "./index.js";
import type { ToWorker } from "./worker-protocol.js";
import { DECODE_TEST_TIMEOUT, expectDecodesThroughMediabunny, installWasmGlobal, removeWasmGlobal } from "./test-utils.js";

const started: string[] = [];
let init: ToWorker | null = null;
let outputMessages = 0;

class StandInWorker {
  onmessage: ((event: { data: unknown }) => void) | null = null;
  onerror: ((event: { message: string }) => void) | null = null;
  private readonly _handle = createDecodeWorkerHandler((message) => {
    if (message.type === "output") outputMessages++;
    setTimeout(() => this.onmessage?.({ data: message }), 0);
  });

  constructor(url: string) {
    started.push(url);
  }

  postMessage(message: ToWorker): void {
    if (message.type === "init") init = message;
    setTimeout(() => void this._handle(message), 0);
  }

  addEventListener(): void {}
  terminate(): void {}
}

const globals = globalThis as Record<string, unknown>;

beforeAll(() => {
  installWasmGlobal();
  globals.Worker = StandInWorker;
  globals.__HEVC_INLINE_WORKER__ = "// the embedded script";
});

afterAll(() => {
  removeWasmGlobal();
  delete globals.Worker;
  delete globals.__HEVC_INLINE_WORKER__;
});

describe("registerHevcDecoder() with the embedded worker", () => {
  // Runs first: a failed registration leaves the next call free
  it("refuses decoder URLs the embedded worker would ignore", async () => {
    await expect(registerHevcDecoder({ wasmUrl: "/hevc-decode.js" })).rejects.toThrow("`workerUrl` or `worker: false`");
  });

  it("refuses a worker URL with `worker: false`", async () => {
    await expect(registerHevcDecoder({ worker: false, workerUrl: "/w.js" })).rejects.toThrow("`worker: false`");
  });

  it("decodes in a worker with no option, loading nothing", async () => {
    await registerHevcDecoder();

    const packetCount = await expectDecodesThroughMediabunny();
    expect(started).toHaveLength(1);
    expect(started[0]).toMatch(/^blob:/);
    expect(init).toMatchObject({ wasmUrl: null, wasmBinaryUrl: null });
    // One answer per packet: every frame came back from the worker
    expect(outputMessages).toBe(packetCount);
  }, DECODE_TEST_TIMEOUT);
});
