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

## Next

Trace where two frames come together: the stage's own commits (Gamescope's headless 120 Hz clock
against the game's), PipeWire's delivery to `stream::ScreenCapture` (two buffers in one process
callback), or the shell's presents (a late pass). Log each handover's and each draw's time for a
few seconds and read which side bunches.
