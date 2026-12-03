# The shell's loop costs millions of instructions a pass with nothing changing

Found 2026-12-03 (ROG Ally) while measuring the hosted view (`plans/painted-wall-hosts-game-view.md`,
step 5), with `tools/process_work.py` and the shell's own `[perf] shell loop in game` line.

## Status

Open.

## Observed

On the Ally (1920x1080 at 120 Hz, AppImage 994f5fe0 plus the step 5 meters), Tomba! as the game:

- Home with nothing moving: the shell's process retires about 647 million user instructions a
  second, about 5.4 million per 120 Hz frame, run to run within 1%. Fedora's Home (3840x2160)
  showed about 2.5 billion a second.
- A game beside the shell in the shared Gamescope, its window not shown: 10.5 million instructions
  a loop pass at p50 (3044 passes over the game), 630 million a second.
- The same game on the stage, its picture drawn every present: 0.37 million a pass at p50.

## Expected

A loop pass with nothing new to draw costs next to nothing: Home at rest and a hidden window under a
game do no per-frame work, as the stage path's own pass shows is possible.

## Next

Count the pass by operation (`lucent::perf::OperationMeter`) on the Ally at Home and in a shared
game to name the owner of the work, then remove it there.
