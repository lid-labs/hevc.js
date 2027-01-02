---
"@hevcjs/core": patch
---

Keep H.264 playback working across segments when WebCodecs emits a new SPS/PPS on a later keyframe. H264Encoder now prepends the updated parameter sets in-band before that keyframe, so decoders do not fail with missing PPS ids that never made it into the init segment's avcC.
