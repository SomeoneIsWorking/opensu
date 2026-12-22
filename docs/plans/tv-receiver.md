---
id: 424
title: A small receiver app that plays an openSU's games on a television without Vulkan
status: in-progress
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

## An existing app as the receiver instead

Asked 2026-12-23: Steam Link's protocol, since the television already has Steam Link. Two protocols have a finished
Android TV app, so openSU would only have to be the host:

- **Steam Remote Play (Steam Link).** Closed. The public work is from the client's side
  (`mariotaku/ihslib`, LGPL-3.0, reverse engineered); a host would have to be worked out, and Valve can change it.
  Steam is a host already, so a game or openSU itself added to Steam can be tried without any of it.
- **GameStream (Moonlight).** Known from both sides. Moonlight for Android runs from API 21, declares Leanback and
  renders without GL or Vulkan. `games-on-whales/wolf` is an MIT host to take from; Sunshine and Moonlight's own
  code are GPL-3.0, so they are read as evidence and not copied. openSU would answer Moonlight's pairing, app
  list and session, and feed it from `src/stream`'s capture and encoder.

GameStream is the first choice if the television plays Steam Link well: it costs a host side and no app, and Moonlight
runs on other devices too. A receiver app of its own stays the fallback.

## Tried on the television

2026-12-23, Moonlight on the Vestel television from Fedora with Sunshine: it pairs, plays the desktop as H.264
(at an unread size, 7.3 Mbit/s), and its controller moves openSU and starts a game. Decode time and feel are not known yet. Building the host side
into openSU is decided the same night, whatever this television's numbers are.
