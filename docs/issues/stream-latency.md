---
id: 256
title: Stream latency
status: open
created: 2026-12-08
updated: 2026-12-08
---

# Stream latency

The player, 2026-12-08 (device not named):

> Can we reduce stream latency?

## Observed

Fedora host (RX, HEVC on VA-API, 1080p60, 40 Mbit/s) to the Ally over the LAN, Roboquest,
2026-12-08, the Ally's `remoteVideo` p50/p95 in ms:

| | encode | send | network | decode | wait | show | total | repeats |
|---|---|---|---|---|---|---|---|---|
| Frame generation Smooth 60 (the Ally's global) | 4.8 | 0.5 | 2.5 | 10.2 | 0.9 | 15.7 | 34.8/36.7 | 0 of 563 |
| Frame generation off | 4.6 | 0.5 | 2.7 | 3.2 | 12.6 | 0.7 | 24.5/25.8 | 253 of 1604 |

- With Smooth 60 on a 60 fps stream nothing is generated (`generated=0`), yet every frame is read
  back to the CPU for the generator (decode 10 ms against 3), uploaded into it, and held by the
  pacer, which flips between generating and at the target at a base of 59.8 to 60.1 fps.
- With it off, `wait` (decoded until the loop takes it) is most of the rest: frames land just
  after the loop's pass, so each waits most of a refresh, and jitter around that phase puts two in
  one pass and none in the next (the repeats).

Recorded before: 38 ms p50, 70 ms p95 on the Kirin T90A tablet over Wi-Fi (HEVC 720p);
about 111 ms against 26 ms on a Mac over Wi-Fi with the playout delay absorbing its link's stalls
(`docs/issues/mac-guest-frame-rate.md`).

## Next

1. Frame generation stays out of a stream that already meets its target: no readback, upload or
   hold while within the tolerance.
2. The loop takes a decoded frame at the phase it arrives at rather than at its next pass.
