---
"@hevcjs/core": patch
"@hevcjs/shaka-plugin": patch
---

Put deadlines on WebCodecs awaits. The encoder's capability probes reject after 5 s with a `WebCodecsTimeoutError`, `checkSupport()` then returns `false`, and `H264Encoder.flush()` rejects once the encoder has returned no chunk for 10 s, so a stuck `VideoEncoder` fails the segment instead of freezing playback with no error (#454). In the Shaka plugin, a failed transmux rejects with a `shaka.util.Error` (`TRANSMUXING_FAILED`), with the segment URI and the original error as data.
