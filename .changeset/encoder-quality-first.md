---
"@hevcjs/core": patch
---

Try the H.264 encoder's `quality` latency mode before `realtime`. On an Apple M4 Pro, Chrome 159 and Safari 27.2 dropped frames silently in `realtime` at low bitrates, and never in `quality`, which encoded as fast or faster (#442). `realtime` remains the fallback for a backend that refuses `quality`.
