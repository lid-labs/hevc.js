---
"@hevcjs/core": minor
---

Keep a transcoded segment at its source length when the H.264 encoder drops frames. Chrome's hardware encoder on macOS returns fewer chunks than frames in realtime mode at tight bitrates, with no error (#442). Chunks are now paired with their frames by timestamp instead of by index, so the picture before a dropped frame holds the screen in its place instead of every later sample shifting by one slot. Drops are logged, and counted in a new optional `droppedFrames` field of `SegmentPerfStat`.
