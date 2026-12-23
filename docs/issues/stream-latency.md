---
id: 256
title: Stream latency
status: open
created: 2026-12-08
updated: 2026-12-23
---

# Stream latency

The player, 2026-12-08 (device not named):

asked to reduce the stream's latency.

The player, 2026-12-08, with a crop of the stream meter on the Mac ("72 ms · ping 5 ms · 39.7 Mb/s ·
49 fps", the dot orange) while the MacBook Air played Zelda3D: Revamped from Fedora: it was laggy.

Fedora's side of that session (21:20 to 21:28): HEVC 1920x1164 at 33 Mbit/s, dropped to 25 once
for a minute when the link lost frames; the stage drew 22023 game frames in about 485 s, so the game
itself made about 45 fps, which the 49 fps on the meter follows. The Mac's own breakdown of the
72 ms is asked of mac-rc.

The Mac's side (build 7e1629c3, its log; per-stage figures are only in `/state`, not logged): Wi-Fi
802.11ax on 5 GHz channel 36, -66 dBm (read after the session). The first picture took 12 s. At
18:24:27 UTC 24% of frames were lost or late and it asked for 45 fps; five seconds later, 18% still
lost, `GuestFit` stepped back to every frame as it should when a step down does not halve the loss,
so the loss was the link's, not the rate's. Live sound ran dry 595 times and dropped 25 over 8
minutes. So the lag was the Wi-Fi link's loss and jitter (which the playout delay absorbs as
latency) on top of a game making about 45 fps.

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

## Done

- Adaptive frame generation waits for the stream to fall short of its target for two seconds and
  stops after ten back at it (`docs/plans/remote-frame-generation.md`). Shown 2026-12-08 on the
  same pair with the Ally's global Smooth 60, while a psxport build loaded the Ally (load 15 to 19):
  with the stream at its target, `framegen waits`, decode 3.2/3.7, show 0.9/1.2, total 16.7/32.3;
  the start burst no longer engages it, Roboquest's dips under 55 fps engage it and the calm after
  them lets it go (three times in 2.5 minutes, logged as `the stream comes at N fps`).

- A guest whose decoder falls behind skips to the next key frame instead of falling further
  behind (`docs/issues/guest-decode-backlog.md`).

- Frame generation reads the decoder's pictures on the GPU instead of reading them back
  (`docs/plans/remote-frame-generation.md`, step 4): decode 2.98 ms p50 while generating, against
  10.2 ms with the readback.

## Next

1. The loop takes a decoded frame at the phase it arrives at rather than at its next pass. The pass
   already takes it after the swapchain acquire (`ShellApp::run`, the `present` callback), so the
   `wait` left is frames decoded a few ms after that take (12.6 ms p50 means about 4 ms after it).
   The pass could wait on `GuestVideo::decodedOne_` for a frame due before a draw deadline, but
   the deadline (refresh after the acquire, less the draw, the GPU and the compositor's latch)
   is not measured: `remoteVideo` ends at submit and SDL GPU gives no present timing. Measure it
   first, with the window's present queue depth (FIFO, SDL's two frames in flight), which may
   hold a frame a refresh more after submit and is not in any figure above.

Left: the measurement of step 1 (when a submitted frame reaches the screen), on a real screen; a
hidden run has none.
