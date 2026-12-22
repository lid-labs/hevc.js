---
"@hevcjs/core": patch
---

Transcoding 8-bit HEVC no longer widens every sample to 16 bits and back before H.264 encoding: the decoder copies 8-bit pictures straight into the I420 buffer the encoder hands to `VideoFrame`. About 15 to 20% less time per frame at 720p and 1080p on Chromium. The public API is unchanged.
