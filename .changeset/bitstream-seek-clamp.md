---
"@hevcjs/core": patch
---

Clamp substream seeks to the end of the slice data. Entry point offsets past the data could wrap on the WASM build's 32-bit `size_t` and make the bitstream reader load up to 8 bytes from outside its buffer; such seeks now stop at the end, as on a truncated stream.
