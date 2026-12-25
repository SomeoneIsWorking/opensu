---
id: 188
title: The hosted view never draws about one game frame in six
status: resolved
created: 2026-12-03
updated: 2026-12-25
---

# The hosted view never draws about one game frame in six

Found 2026-12-03 (ROG Ally) by the step 5 meters of `plans/opensu-hosts-game-view.md`.

## Status

Fixed 2026-12-03: `HostedPicture` draws each frame once, in order, with at most one waiting.
Open again 2026-12-23 for a stall about once a second on a PC that streams, not traced; see the end.

## Observed

Ally, 1920x1080 at 120 Hz, games on the stage, Tomba! (DuckStation, about 60 frames a second) for
about 52 s from launch, two runs:

- `[perf] stage frames never drawn`: 531 and 529 of 3421 and 3403 frames the stage handed over
  were replaced by a newer one before any present drew them (15.5%, about 10 a second).
- `[perf] stage frames per present`: p50 0, p99 2, max 3 over about 6200 presents.
- `[perf] stage frame age at draw`: p50 5.0 and 4.6 ms, p99 13.4 ms, max 16.4 ms from PipeWire
  handing a frame over to the shell drawing it.

A 60 frames a second game on a 120 Hz shell should give every present 0 or 1 new frame and draw
them all; in the shared Gamescope the display shows each of the game's frames.

## Traced

2026-12-03, a handover and a draw logged for 16 s of Tomba! on the Ally:

- The shell's draws are not one per vblank. Of 1957 gaps between draws, 1243 are 8 ms, but 287
  come within 1 ms of the one before and 242 are 16 ms: the display paces the presents (FIFO), and
  `acquire` returns at once while a swapchain image is free, so the loop draws twice back to back
  and then waits two vblanks. A stage frame that lands in that wait is replaced before a draw.
- The stage hands over 68 frames a second for a 60 frames a second game, 143 of them 1 to 2 ms
  after the one before: Gamescope composites some game frames twice, or the game presents in pairs.
- Trying one frame in flight (`SDL_SetGPUAllowedFramesInFlight(device, 1)` in `ShellWindow`):
  frames never drawn fell to 162 of 1822 (8.9%, one run), the draws still bunched (157 gaps under
  1 ms, 155 of 16 ms); not kept.

## Cause

`app/hosted_picture.cpp:HostedPicture` kept only the newest frame, so a frame that arrived before
the next present while another was still waiting was replaced unseen, and the bunched presents and
paired handovers above made that about one frame in six.

## Fix

`HostedPicture` queues the frames and each present draws the oldest; one more may wait, and only a
frame beyond that goes back to Gamescope undrawn. Ally, Tomba! about 51 s from launch, two runs:

- `[perf] stage frames never drawn`: 58 of 2957 and 38 of 3347 (2.0% and 1.1%).
- `[perf] stage frame age at draw`: p50 6.1 and 3.2 ms, p99 23.0 and 16.1 ms, max 32.1 and
  23.6 ms; the waiting frame costs up to two more vblanks of delay.

Left: pacing the shell's draws to the display (one per vblank, just before the present) would
remove the bunching and the extra delay; whether the paired handovers are new game frames is not
yet told apart.

## Seen again while streaming

2026-12-23, Fedora desktop, openSU 0.7.2-757-gb75a53575 hidden at 1280x720, Absolute Drift (native, 60 frames a second)
streamed to two hidden guests on the same machine, nothing else running on it (`tools/trailer`, the take `remote`):

- The PC's own picture stands still for 11 to 14 frames about once a second; the guests' pictures of the same game,
  recorded at the same moment, do not (59.7 different pictures a second).
- `[perf] stage frames per present`: p99 13, max 31. `[perf] stage frames never drawn`: 2111 of 6432.
- Not told apart yet: a visible window, and a run without the recording of the PC's own window.

Noticed by the user 2026-12-24 in the trailer's remote play scene: the PC's side lags heavily while the tablet's is smooth.

2026-12-24: the once-a-second part of it was openSU listing every process on its frame loop (521, fixed in 9f3dd311a), three
times over on a stream's host. The trailer's takes between the two fixes of the picture's queue and this one had 1.4 to
3.9 % of the frames never drawn, against 33 %. A stream's host with both fixes
(2026-12-24, 0.7.2 main at da5449a73 with uncommitted work, Hades to a hidden tablet, the PC busy with other builds): the stall
every second is gone from the PC's picture, which before stood still for 50 to 67 ms once a second for the whole clip. What is
left, 5 short stalls in the first 3 s, the tablet's picture has too.

2026-12-25: closed. The stall every second was the process listing on the frame loop, gone since 9f3dd311a, and the frames
never drawn fell from 33 % to at most 3.9 %. The stalls of a stream's first seconds are its start, on both sides.
