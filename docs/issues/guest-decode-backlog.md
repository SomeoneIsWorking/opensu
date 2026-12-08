---
id: 258
title: A guest whose decoder falls behind never catches up
status: open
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

## Cause (to confirm)

`stream/guest_video.cpp`: `take` queues every packet and the decode thread decodes them all in
order; nothing drops queued frames when they are already older than the playout window, and an
HEVC or H.264 P-frame cannot be skipped without a key frame.

## Next

When the oldest queued packet is older than the playout window by more than a frame or two, drop
the queue and ask the host for a key frame (the path a lost packet already takes), counted as
late.
