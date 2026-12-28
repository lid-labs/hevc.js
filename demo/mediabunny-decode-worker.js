"use strict";
(() => {
  // packages/core/dist/chunk-TX6VFVZH.js
  var FIELDS = [
    "y",
    "cb",
    "cr",
    "width",
    "height",
    "stride_y",
    "stride_c",
    "chroma_width",
    "chroma_height",
    "bit_depth",
    "poc",
    "cvs_id",
    "bytes_per_sample"
  ];
  function parseFrameLayout(spec) {
    const parsed = /* @__PURE__ */ new Map();
    for (const field of spec.split(",")) {
      const sep = field.indexOf(":");
      if (sep < 0) throw new Error(`HEVCFrame layout: malformed field ${JSON.stringify(field)}`);
      const name = field.slice(0, sep);
      const value = Number(field.slice(sep + 1));
      if (!Number.isInteger(value) || value < 0) {
        throw new Error(`HEVCFrame layout: ${name} is not a byte offset (${field})`);
      }
      parsed.set(name, value);
    }
    const offset = {};
    for (const name of FIELDS) {
      const value = parsed.get(name);
      if (value === void 0) throw new Error(`HEVCFrame layout: missing ${name}`);
      offset[name] = value;
    }
    const size = parsed.get("_size");
    if (size === void 0) throw new Error("HEVCFrame layout: missing _size");
    return { offset, size };
  }
  var HEVCDecoder = class _HEVCDecoder {
    constructor(module) {
      this._m = module;
      this._api = {
        create: module.cwrap("hevc_decoder_create", "number", []),
        destroy: module.cwrap("hevc_decoder_destroy", null, ["number"]),
        decode: module.cwrap("hevc_decoder_decode", "number", ["number", "number", "number"]),
        getFrameCount: module.cwrap("hevc_decoder_get_frame_count", "number", ["number"]),
        getFrame: module.cwrap("hevc_decoder_get_frame", "number", ["number", "number", "number"]),
        getInfo: module.cwrap("hevc_decoder_get_info", "number", ["number", "number"]),
        feed: module.cwrap("hevc_decoder_feed", "number", ["number", "number", "number"]),
        drain: module.cwrap("hevc_decoder_drain", "number", ["number", "number"]),
        getDrainedFrame: module.cwrap("hevc_decoder_get_drained_frame", "number", ["number", "number", "number"]),
        flush: module.cwrap("hevc_decoder_flush", "number", ["number"]),
        getSuppressedPictureCount: module.cwrap("hevc_decoder_get_suppressed_picture_count", "number", ["number"]),
        takeSuppressedPictures: module.cwrap("hevc_decoder_take_suppressed_pictures", "number", ["number", "number", "number"]),
        getDroppedPictureCount: module.cwrap("hevc_decoder_get_dropped_picture_count", "number", ["number"]),
        frameLayout: module.cwrap("hevc_frame_layout", "string", [])
      };
      this._layout = parseFrameLayout(this._api.frameLayout());
      this._dec = this._api.create();
      if (!this._dec) throw new Error("Failed to create HEVC decoder");
    }
    /**
     * Create a new decoder instance. Loads the WASM module.
     */
    static async create(options) {
      const factoryOpts = {};
      if (options?.wasmBinaryUrl) {
        factoryOpts.locateFile = () => options.wasmBinaryUrl;
      }
      const g = globalThis;
      if (typeof g.HEVCDecoderModule === "function") {
        const module2 = await g.HEVCDecoderModule(factoryOpts);
        return new _HEVCDecoder(module2);
      }
      const wasmUrl = options?.wasmUrl ?? "./wasm/hevc-decode.js";
      const mod = await import(
        /* @vite-ignore */
        wasmUrl
      );
      const fn = mod.default ?? mod;
      const module = await fn(factoryOpts);
      return new _HEVCDecoder(module);
    }
    /**
     * Decode a complete HEVC bitstream.
     * @param data Raw .265 bitstream bytes
     */
    decode(data) {
      const m = this._m;
      const ptr = m._malloc(data.length);
      try {
        m.HEAPU8.set(data, ptr);
        const ret = this._api.decode(this._dec, ptr, data.length);
        if (ret !== 0) throw new Error(`Decode failed (code ${ret})`);
        const count = this._api.getFrameCount(this._dec);
        const frames = [];
        for (let i = 0; i < count; i++) {
          const frame = this._extractFrame(i);
          if (frame) frames.push(frame);
        }
        const info = this._extractInfo();
        return { frames, info };
      } finally {
        m._free(ptr);
      }
    }
    /** Number of decoded frames available */
    get frameCount() {
      return this._api.getFrameCount(this._dec);
    }
    /** Get stream info (available after decode) */
    get info() {
      return this._extractInfo();
    }
    _extractFrame(index) {
      const m = this._m;
      const framePtr = m._malloc(this._layout.size);
      try {
        const ret = this._api.getFrame(this._dec, index, framePtr);
        if (ret !== 0) return null;
        return this._readFrameFromPtr(framePtr, false);
      } finally {
        m._free(framePtr);
      }
    }
    _extractDrainedFrame(index, packed) {
      const m = this._m;
      const framePtr = m._malloc(this._layout.size);
      try {
        const ret = this._api.getDrainedFrame(this._dec, index, framePtr);
        if (ret !== 0) return null;
        return this._readFrameFromPtr(framePtr, packed);
      } finally {
        m._free(framePtr);
      }
    }
    /**
     * With `packed`, an 8-bit picture comes out as consecutive Uint8Array views
     * of one I420 buffer, which toI420() hands to the encoder as it is (#440).
     * Without it, or above 8 bits, the planes are Uint16Array.
     */
    _readFrameFromPtr(framePtr, packed) {
      const m = this._m;
      const at = this._layout.offset;
      const yPtr = m.getValue(framePtr + at.y, "*");
      const cbPtr = m.getValue(framePtr + at.cb, "*");
      const crPtr = m.getValue(framePtr + at.cr, "*");
      const width = m.getValue(framePtr + at.width, "i32");
      const height = m.getValue(framePtr + at.height, "i32");
      const strideY = m.getValue(framePtr + at.stride_y, "i32");
      const strideC = m.getValue(framePtr + at.stride_c, "i32");
      const cw = m.getValue(framePtr + at.chroma_width, "i32");
      const ch = m.getValue(framePtr + at.chroma_height, "i32");
      const bd = m.getValue(framePtr + at.bit_depth, "i32");
      const poc = m.getValue(framePtr + at.poc, "i32");
      const cvsId = m.getValue(framePtr + at.cvs_id, "i32");
      const bps = m.getValue(framePtr + at.bytes_per_sample, "i32");
      if (packed && bps === 1) {
        const ySize = width * height;
        const cSize = cw * ch;
        const i420 = new Uint8Array(ySize + cSize * 2);
        const y2 = copyBytePlane(m.HEAPU8, yPtr, width, height, strideY, i420.subarray(0, ySize));
        const cb2 = copyBytePlane(m.HEAPU8, cbPtr, cw, ch, strideC, i420.subarray(ySize, ySize + cSize));
        const cr2 = copyBytePlane(m.HEAPU8, crPtr, cw, ch, strideC, i420.subarray(ySize + cSize));
        return { y: y2, cb: cb2, cr: cr2, width, height, chromaWidth: cw, chromaHeight: ch, bitDepth: bd, poc, cvsId };
      }
      const y = copyPlane(m, yPtr, width, height, strideY, bps);
      const cb = copyPlane(m, cbPtr, cw, ch, strideC, bps);
      const cr = copyPlane(m, crPtr, cw, ch, strideC, bps);
      return { y, cb, cr, width, height, chromaWidth: cw, chromaHeight: ch, bitDepth: bd, poc, cvsId };
    }
    _extractInfo() {
      const m = this._m;
      const infoPtr = m._malloc(24);
      try {
        const ret = this._api.getInfo(this._dec, infoPtr);
        if (ret !== 0) return null;
        return {
          width: m.getValue(infoPtr, "i32"),
          height: m.getValue(infoPtr + 4, "i32"),
          bitDepth: m.getValue(infoPtr + 8, "i32"),
          chromaFormat: m.getValue(infoPtr + 12, "i32"),
          profile: m.getValue(infoPtr + 16, "i32"),
          level: m.getValue(infoPtr + 20, "i32")
        };
      } finally {
        m._free(infoPtr);
      }
    }
    // --- Incremental API (streaming) ---
    /**
     * Feed a chunk of data containing one or more complete NAL units.
     * The decoder accumulates parameter sets and decodes pictures incrementally.
     * Call drain() after each feed() to retrieve output-ready frames.
     */
    feed(data) {
      const m = this._m;
      const ptr = m._malloc(data.length);
      try {
        m.HEAPU8.set(data, ptr);
        const ret = this._api.feed(this._dec, ptr, data.length);
        if (ret !== 0) throw new Error(`Feed failed (code ${ret})`);
      } finally {
        m._free(ptr);
      }
    }
    /**
     * Drain output-ready frames from the decoder (§C.5.2 bumping process).
     * Returns frames in display order, only when ready per DPB constraints.
     *
     * Planes are copied out of the WASM heap, so the returned frames stay
     * valid across later feed() and destroy() calls. Draining after every
     * feed() is what keeps the DPB at its bound — the decoder cannot reclaim
     * a picture before it has been bumped out. See docs/memory-envelope.md.
     */
    drain() {
      return this._drain(false);
    }
    /**
     * drain(), with 8-bit planes left as Uint8Array (see DecodedFrame).
     * @internal Public as drain() at the next major of @hevcjs/core, see #444.
     */
    drainDecoded() {
      return this._drain(true);
    }
    _drain(packed) {
      const m = this._m;
      const countPtr = m._malloc(4);
      try {
        const ret = this._api.drain(this._dec, countPtr);
        if (ret !== 0) return [];
        const count = m.getValue(countPtr, "i32");
        const frames = [];
        for (let i = 0; i < count; i++) {
          const frame = this._extractDrainedFrame(i, packed);
          if (frame) frames.push(frame);
        }
        return frames;
      } finally {
        m._free(countPtr);
      }
    }
    /**
     * Flush all remaining frames from the DPB (call at end of stream).
     * Returns all buffered frames in display order.
     */
    flush() {
      return this._flush(false);
    }
    /**
     * flush(), with 8-bit planes left as Uint8Array (see DecodedFrame).
     * @internal Public as flush() at the next major of @hevcjs/core, see #444.
     */
    flushDecoded() {
      return this._flush(true);
    }
    _flush(packed) {
      const ret = this._api.flush(this._dec);
      if (ret !== 0) return [];
      const m = this._m;
      const countPtr = m._malloc(4);
      try {
        const frames = [];
        const framePtr = m._malloc(this._layout.size);
        try {
          for (let i = 0; ; i++) {
            const r = this._api.getDrainedFrame(this._dec, i, framePtr);
            if (r !== 0) break;
            frames.push(this._readFrameFromPtr(framePtr, packed));
          }
        } finally {
          m._free(framePtr);
        }
        return frames;
      } finally {
        m._free(countPtr);
      }
    }
    /**
     * The pictures decoded since the last call that will never be output:
     * PicOutputFlag was 0 (§C.3.1, §8.1), or a new sequence emptied them from
     * the DPB without output (§C.5.2.2). Empties the list.
     *
     * A caller that maps output frames onto per-sample timestamps needs these:
     * the sample that carried such a picture produces no frame, and without
     * knowing which one it was, every later frame of the segment takes the
     * timestamp of its predecessor. Each one comes with its CVS, since POC
     * restarts at every IRAP and alone cannot order pictures across one.
     */
    takeSuppressedPictures() {
      const m = this._m;
      const count = this._api.getSuppressedPictureCount(this._dec);
      if (count <= 0) return [];
      const ptr = m._malloc(count * 8);
      try {
        const written = this._api.takeSuppressedPictures(this._dec, ptr, count);
        if (written < 0) return [];
        const out = [];
        for (let i = 0; i < written; i++) {
          out.push({
            cvsId: m.getValue(ptr + i * 8, "i32"),
            poc: m.getValue(ptr + i * 8 + 4, "i32")
          });
        }
        return out;
      } finally {
        m._free(ptr);
      }
    }
    /**
     * Pictures dropped since this decoder was created. A picture that fails to
     * decode is dropped, and so are the pictures after it until the next IRAP
     * picture, which may reference it; the rest of the buffer is still decoded.
     * `decode()` and `feed()` throw only when a call decoded no picture and
     * dropped at least one. A count that grows tells a damaged stream from a
     * healthy one. Dropped pictures are not in `takeSuppressedPictures()`: to
     * map frames onto per-sample timestamps, feed one access unit per call,
     * where each dropped picture throws.
     */
    get droppedPictures() {
      return this._api.getDroppedPictureCount(this._dec);
    }
    /** Release decoder resources */
    destroy() {
      if (this._dec) {
        this._api.destroy(this._dec);
        this._dec = 0;
      }
    }
  };
  function copyBytePlane(heap, ptr, width, height, stride, out) {
    for (let y = 0; y < height; y++) {
      out.set(heap.subarray(ptr + y * stride, ptr + y * stride + width), y * width);
    }
    return out;
  }
  function copyPlane(m, ptr, width, height, stride, bytesPerSample) {
    const out = new Uint16Array(width * height);
    const heap = bytesPerSample === 1 ? m.HEAPU8 : m.HEAPU16;
    const base = bytesPerSample === 1 ? ptr : ptr >> 1;
    for (let y = 0; y < height; y++) {
      out.set(heap.subarray(base + y * stride, base + y * stride + width), y * width);
    }
    return out;
  }

  // packages/mediabunny-plugin/src/bitstream.ts
  function packetToAnnexB(data, nalLengthSize) {
    if (nalLengthSize === 0) return data;
    const nalUnits = [];
    let off = 0;
    while (off + nalLengthSize <= data.byteLength) {
      let size = 0;
      for (let i = 0; i < nalLengthSize; i++) size = size * 256 + data[off + i];
      off += nalLengthSize;
      if (off + size > data.byteLength) throw new Error("NAL unit overruns its packet");
      nalUnits.push(data.subarray(off, off + size));
      off += size;
    }
    return joinAnnexB(nalUnits);
  }
  function joinAnnexB(nalUnits) {
    const out = new Uint8Array(nalUnits.reduce((sum, n) => sum + 4 + n.byteLength, 0));
    let off = 0;
    for (const nal of nalUnits) {
      out[off + 3] = 1;
      out.set(nal, off + 4);
      off += 4 + nal.byteLength;
    }
    return out;
  }

  // packages/mediabunny-plugin/src/frames.ts
  function packFrame(frame, i420p10) {
    const ySize = frame.y.length;
    const cSize = frame.cb.length;
    const { width, height, cvsId, poc } = frame;
    if (frame.bitDepth === 10 && i420p10) {
      const data2 = new Uint16Array(ySize + 2 * cSize);
      data2.set(frame.y);
      data2.set(frame.cb, ySize);
      data2.set(frame.cr, ySize + cSize);
      return { format: "I420P10", data: data2, width, height, cvsId, poc };
    }
    const data = new Uint8Array(ySize + 2 * cSize);
    if (frame.bitDepth > 8) {
      const shift = frame.bitDepth - 8;
      let off = 0;
      for (const plane of [frame.y, frame.cb, frame.cr]) {
        for (let i = 0; i < plane.length; i++) data[off + i] = plane[i] >> shift;
        off += plane.length;
      }
    } else {
      data.set(frame.y);
      data.set(frame.cb, ySize);
      data.set(frame.cr, ySize + cSize);
    }
    return { format: "I420", data, width, height, cvsId, poc };
  }

  // packages/mediabunny-plugin/src/decode-worker.ts
  function createDecodeWorkerHandler(post) {
    let decoder = null;
    let nalLengthSize = 0;
    let i420p10 = false;
    const handle = async (message) => {
      switch (message.type) {
        case "init": {
          if (message.wasmUrl !== null && typeof importScripts === "function") importScripts(message.wasmUrl);
          decoder = await HEVCDecoder.create({ wasmBinaryUrl: message.wasmBinaryUrl ?? void 0 });
          nalLengthSize = message.nalLengthSize;
          i420p10 = message.i420p10;
          if (message.parameterSets) decoder.feed(message.parameterSets);
          post({ type: "ready" }, []);
          break;
        }
        case "decode": {
          decoder.feed(packetToAnnexB(new Uint8Array(message.data), nalLengthSize));
          const suppressed = decoder.takeSuppressedPictures();
          const frames = decoder.drain().map((frame) => packFrame(frame, i420p10));
          post({ type: "output", suppressed, frames }, buffersOf(frames));
          break;
        }
        case "flush": {
          const frames = decoder.flush().map((frame) => packFrame(frame, i420p10));
          post({ type: "flushed", frames }, buffersOf(frames));
          break;
        }
        case "close":
          decoder?.destroy();
          decoder = null;
          break;
      }
    };
    let queue = Promise.resolve();
    return (message) => {
      queue = queue.then(() => handle(message)).catch((error) => {
        post({ type: "error", message: error instanceof Error ? error.message : String(error) }, []);
      });
      return queue;
    };
  }
  function buffersOf(frames) {
    return frames.map((frame) => frame.data.buffer);
  }
  if (typeof WorkerGlobalScope !== "undefined" && self instanceof WorkerGlobalScope) {
    const handle = createDecodeWorkerHandler((message, transfer) => self.postMessage(message, transfer));
    self.onmessage = (event) => void handle(event.data);
  }
})();
//# sourceMappingURL=mediabunny-decode-worker.js.map
