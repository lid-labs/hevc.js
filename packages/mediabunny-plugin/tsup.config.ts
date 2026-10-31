import { readFileSync } from "node:fs";
import { defineConfig } from "tsup";

const WASM_DIR = "../core/wasm/";

/**
 * The script of the default worker, embedded in the main bundle as a string
 * so that an app has no file to serve: the glue, the binary as base64, then
 * the worker. Concatenated rather than evaluated at runtime, which a Content
 * Security Policy would need `unsafe-eval` for.
 */
function inlineWorkerScript(): string {
  const glue = readFileSync(`${WASM_DIR}hevc-decode.js`, "utf8");
  const wasm = readFileSync(`${WASM_DIR}hevc-decode.wasm`).toString("base64");
  const worker = readFileSync("dist/decode-worker.js", "utf8").replace(/^\/\/# sourceMappingURL=.*$/m, "");
  // Hands the binary to the factory HEVCDecoder.create() picks up, which would
  // otherwise fetch it. instantiateWasm, as this glue refuses Module.wasmBinary;
  // compiled first, as a failure inside the hook would never settle the factory.
  const binary = `(() => {
  const factory = HEVCDecoderModule;
  const bytes = Uint8Array.from(atob(${JSON.stringify(wasm)}), c => c.charCodeAt(0));
  HEVCDecoderModule = async options => {
    const module = await WebAssembly.compile(bytes);
    return factory({
      ...options,
      instantiateWasm(imports, receiveInstance) {
        receiveInstance(new WebAssembly.Instance(module, imports), module);
        return {};
      },
    });
  };
})();`;
  return [glue, binary, worker].join("\n");
}

export default defineConfig({
  entry: ["src/index.ts"],
  format: ["esm"],
  dts: false,
  clean: false,
  sourcemap: true,
  outDir: "dist",
  external: ["mediabunny", "mp4box"],
  define: { __HEVC_INLINE_WORKER__: JSON.stringify(inlineWorkerScript()) },
});
