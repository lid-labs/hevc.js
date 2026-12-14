---
"@hevcjs/mediabunny-plugin": minor
---

`registerHevcDecoder()` now works with no option and no file to serve: it decodes
in a Web Worker started from a script embedded in the package, WASM decoder
included. The package grows to 525 KB, 189 KB gzipped.

Decoding used to run on the page's thread without `workerUrl`; `worker: false`
keeps that behaviour. `workerUrl` stays, for a Content Security Policy that
refuses `worker-src blob:`. `wasmUrl` and `wasmBinaryUrl` now need `workerUrl` or
`worker: false`, and are refused otherwise rather than ignored.
