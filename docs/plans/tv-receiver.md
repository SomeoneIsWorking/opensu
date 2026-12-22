---
id: 424
title: A small receiver app that plays an openSU's games on a television without Vulkan
status: planned
created: 2026-12-23
---

# A small receiver app that plays an openSU's games on a television without Vulkan

Asked as a thought on 2026-12-23, after the living-room television turned out to have no Vulkan
([android-tv.md](android-tv.md)): either a second renderer for openSU, or only a simple receiver. The doubt is
whether the television can decode and show a stream in real time.

## Shape

- An Android app of its own: the paired openSUs' games as a plain list in system views, then the stream. No gpu2d, no
  Vulkan, no runner.
- It uses the pairing and the stream in `src/lan` and `src/stream` as they are.
- MediaCodec draws straight to a `SurfaceView`. The tablet's slow part, pictures turned into RGBA on the CPU
  (`docs/issues/tablet-decode-bound-by-rgba.md`), is not on that path.

## First: whether this television can

Before any of it is written, measured on the set with a test app and a low-latency 1080p60 clip:

- its H.264 and HEVC hardware decoders, and whether they offer `FEATURE_LowLatency` (Android 11);
- time from a frame in to its picture out, at the median and p95, and how many frames the decoder holds;
- pictures shown per second, and the Wi-Fi's throughput and jitter from the host.

A television whose decoder holds many frames still shows video smoothly and plays badly; that ends the plan for it.
