# The hosted view never draws about one game frame in six

Found 2026-12-03 (ROG Ally) by the step 5 meters of `plans/painted-wall-hosts-game-view.md`.

## Status

Open; blocks step 6 (the hosted view on by default).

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

## Next

- Pace the shell's draws to the display while the stage shows: take the picture once per vblank
  just before the present (Gamescope's present timing or the swapchain's present-wait), rather
  than when the loop happens to run.
- Tell apart the stage's paired handovers: whether the second is a new game frame (compare the
  game's own present count) or a recomposite of the same one, which a drop does not show.
