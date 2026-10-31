import { defineConfig } from "tsup";

// Built before tsup.config.ts, which embeds the result in the main bundle
export default defineConfig({
  // Also served as is with `workerUrl`, and started with new Worker(): self-contained
  entry: ["src/decode-worker.ts"],
  format: ["iife"],
  dts: false,
  clean: true,
  sourcemap: true,
  outDir: "dist",
  noExternal: [/.*/],
});
