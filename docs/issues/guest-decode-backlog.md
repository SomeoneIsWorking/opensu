---
id: 258
title: A guest whose decoder falls behind never catches up
status: resolved
created: 2026-12-08
updated: 2026-12-08
---

# A guest whose decoder falls behind never catches up

Found 2026-12-08 on the Ally as a guest of this PC (Roboquest, HEVC 1080p60 through VA-API) while
a psxport build loaded the Ally (load average 15 to 19), proving `docs/issues/stream-latency.md`.

## Observed

- With frame generation reading every picture back (CPU RGBA), the decoder thread made about
  39 frames a second against 60 sent: `decode` (received to decoded) grew from 12 s to 25 s p50
  over 75 seconds and kept growing, so the picture was that far behind the game.
- With the pictures on the GPU, a load spike still left `decode` at 5.9 s p50 for a stretch before
  it drained.
- `GuestFit` asked for 30 frames a second only after 100 seconds (16% lost or late), and asking
  for fewer does not drop what is already queued.

## Cause

`stream/guest_video.cpp`, `GuestVideo::decodeLoop`: every queued hardware-codec packet was decoded
in order however long it had waited; only PyroWave's frames were ever skipped as late.

## Fix

`stream::LatePackets` (`late_packets.hpp`): a hardware codec's packet queued longer than
`queuedMostUs` (100 ms) is skipped and counted late. The gap leaves the frames after it nothing to
build on (`PredictedFrames`), so they are put together without decoding until the key frame the
guest then asks for, and the decoder resumes at the present.

Shown 2026-12-08 on the same pair under the same psxport build (load 13 to 16), Roboquest for
2.5 minutes: `decode` p50/p95 37/105, 91/169, 75/134, 35/76 and 28/55 ms at 30-second samples,
356 frames skipped late, against 12 s growing to 25 s before.
