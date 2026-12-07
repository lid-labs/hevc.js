---
"@hevcjs/core": patch
---

Place segments made of several fragments (CMAF chunks) at their own decode time. Their `tfdt` was ignored, so after a seek the transcoded media was appended at the end of the buffer and playback did not resume.
