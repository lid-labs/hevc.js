---
"@hevcjs/core": patch
---

Reject PPS, SPS and slice header values outside the ranges H.265 sets for them. A malformed or crafted stream could make the decoder read or write outside its buffers (merge candidate list, tile scan tables, dequantisation tables); such parameter sets and slices are now rejected. Valid streams are unaffected (JCT-VC conformance 147/147).
