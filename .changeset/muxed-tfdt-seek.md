---
'@hevcjs/core': patch
---

Fix playback stalling after a seek in muxed audio+video HEVC renditions: each track of a muxed segment is now placed from its own `tfdt`.
