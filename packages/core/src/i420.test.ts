import { describe, expect, it } from "vitest";
import { toI420 } from "./i420.js";
import type { DecodedFrame } from "./types.js";

/**
 * The 8-bit fast path must hand the encoder exactly the bytes the original
 * per-sample loop produced (#440). That loop is kept here verbatim as the
 * reference, and every plane layout the encoder can receive is checked
 * against it.
 */
function referenceI420(frame: DecodedFrame): Uint8Array {
  const shift = frame.bitDepth > 8 ? frame.bitDepth - 8 : 0;
  const ySize = frame.width * frame.height;
  const cSize = frame.chromaWidth * frame.chromaHeight;
  const i420 = new Uint8Array(ySize + cSize * 2);
  for (let i = 0; i < ySize; i++) {
    const v = frame.y[i]! >> shift;
    i420[i] = v > 255 ? 255 : v;
  }
  for (let i = 0; i < cSize; i++) {
    const v = frame.cb[i]! >> shift;
    i420[ySize + i] = v > 255 ? 255 : v;
  }
  for (let i = 0; i < cSize; i++) {
    const v = frame.cr[i]! >> shift;
    i420[ySize + cSize + i] = v > 255 ? 255 : v;
  }
  return i420;
}

const W = 6;
const H = 4;
const CW = W >> 1;
const CH = H >> 1;

/** Deterministic samples in [0, max], different on each plane. */
function samples(n: number, max: number, seed: number): number[] {
  return Array.from({ length: n }, (_, i) => (i * 37 + seed * 101) % (max + 1));
}

function frameOf(y: Uint8Array | Uint16Array, cb: Uint8Array | Uint16Array,
                 cr: Uint8Array | Uint16Array, bitDepth: number): DecodedFrame {
  return { y, cb, cr, width: W, height: H, chromaWidth: CW, chromaHeight: CH, bitDepth, poc: 0, cvsId: 0 };
}

describe("toI420", () => {
  const y8 = samples(W * H, 255, 1);
  const cb8 = samples(CW * CH, 255, 2);
  const cr8 = samples(CW * CH, 255, 3);

  it("returns the decoder's packed 8-bit buffer as it is", () => {
    const packed = new Uint8Array([...y8, ...cb8, ...cr8]);
    const frame = frameOf(
      packed.subarray(0, W * H),
      packed.subarray(W * H, W * H + CW * CH),
      packed.subarray(W * H + CW * CH),
      8,
    );

    const out = toI420(frame);

    expect(out.buffer).toBe(packed.buffer);
    expect([...out]).toEqual([...referenceI420(frame)]);
  });

  it("copies separate 8-bit planes", () => {
    const frame = frameOf(new Uint8Array(y8), new Uint8Array(cb8), new Uint8Array(cr8), 8);

    expect([...toI420(frame)]).toEqual([...referenceI420(frame)]);
  });

  it("copies 8-bit views of a larger buffer that are not laid out as I420", () => {
    // Same buffer, but chroma before luma: handing the buffer over would
    // swap the planes.
    const buf = new Uint8Array([...cb8, ...cr8, ...y8]);
    const frame = frameOf(
      buf.subarray(2 * CW * CH),
      buf.subarray(0, CW * CH),
      buf.subarray(CW * CH, 2 * CW * CH),
      8,
    );

    const out = toI420(frame);

    expect(out.buffer).not.toBe(buf.buffer);
    expect([...out]).toEqual([...referenceI420(frame)]);
  });

  it("narrows 8-bit samples held in Uint16Array planes, as the public API returns them", () => {
    const frame = frameOf(new Uint16Array(y8), new Uint16Array(cb8), new Uint16Array(cr8), 8);

    expect([...toI420(frame)]).toEqual([...referenceI420(frame)]);
  });

  it("shifts 10-bit samples down to 8 bits", () => {
    const frame = frameOf(
      new Uint16Array(samples(W * H, 1023, 4)),
      new Uint16Array(samples(CW * CH, 1023, 5)),
      new Uint16Array(samples(CW * CH, 1023, 6)),
      10,
    );

    const out = toI420(frame);

    expect([...out]).toEqual([...referenceI420(frame)]);
    expect(Math.max(...out)).toBeGreaterThan(200);
  });
});
