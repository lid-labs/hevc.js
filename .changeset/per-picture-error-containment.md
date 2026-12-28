---
"@hevcjs/core": minor
---

A picture that fails to decode no longer discards the whole buffer passed to `decode()` or `feed()`: it is dropped, the pictures after it are skipped until the next IRAP picture, and the rest of the buffer is decoded (#459). A call throws only when it decoded no picture and dropped at least one. New `HEVCDecoder.droppedPictures` (and `hevc_decoder_get_dropped_picture_count()` in the C API) counts the dropped pictures, to tell a damaged stream from a healthy one.
