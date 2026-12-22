import type { DecodedFrame } from "./types.js";

/**
 * The frame as one I420 buffer (Y, then Cb, then Cr, 8 bits per sample), the
 * layout `new VideoFrame(data, { format: "I420" })` reads.
 *
 * - 8-bit planes that are already consecutive views of one buffer, as
 *   `HEVCDecoder.drainDecoded()` returns them: that buffer, no copy.
 * - other 8-bit planes: copied as they are.
 * - 16-bit planes: shifted down to 8 bits and clamped, one sample at a time.
 *   That is also the path of an 8-bit frame from the public API, whose planes
 *   are always `Uint16Array`.
 */
export function toI420(frame: DecodedFrame): Uint8Array {
  const ySize = frame.width * frame.height;
  const cSize = frame.chromaWidth * frame.chromaHeight;
  const { y, cb, cr } = frame;

  if (y instanceof Uint8Array && cb instanceof Uint8Array && cr instanceof Uint8Array) {
    const buf = y.buffer;
    if (cb.buffer === buf && cr.buffer === buf
        && cb.byteOffset === y.byteOffset + ySize
        && cr.byteOffset === cb.byteOffset + cSize) {
      return new Uint8Array(buf, y.byteOffset, ySize + cSize * 2);
    }
    const i420 = new Uint8Array(ySize + cSize * 2);
    i420.set(y);
    i420.set(cb, ySize);
    i420.set(cr, ySize + cSize);
    return i420;
  }

  const shift = frame.bitDepth > 8 ? frame.bitDepth - 8 : 0;
  const i420 = new Uint8Array(ySize + cSize * 2);
  for (let i = 0; i < ySize; i++) {
    const v = y[i]! >> shift;
    i420[i] = v > 255 ? 255 : v;
  }
  for (let i = 0; i < cSize; i++) {
    const v = cb[i]! >> shift;
    i420[ySize + i] = v > 255 ? 255 : v;
  }
  for (let i = 0; i < cSize; i++) {
    const v = cr[i]! >> shift;
    i420[ySize + cSize + i] = v > 255 ? 255 : v;
  }
  return i420;
}
