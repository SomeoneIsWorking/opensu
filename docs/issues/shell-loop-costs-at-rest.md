---
id: 189
title: The shell's loop costs millions of instructions a pass with nothing changing
status: resolved
created: 2026-12-03
updated: 2026-12-23
---

# The shell's loop costs millions of instructions a pass with nothing changing

Found 2026-12-03 (ROG Ally) while measuring the hosted view (`plans/opensu-hosts-game-view.md`,
step 5), with `tools/process_work.py` and the shell's own `[perf] shell loop in game` line (now `[perf] shell loop in game, …`).

## Status

Fixed by plan 271, on Fedora and on the Ally.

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

## Traced

2026-12-03, the Ally at Home with nothing moving (three frames over 1.3 s byte-identical), the
loop thread's user instructions split by checkpoints, mean per pass over 3091 passes:

- The loop outside the present: about 0.5 M (services 0.28 M, `Shell::tick` 0.12 M).
- `ShellWindow::present`: 4.94 M, of which acquiring the swapchain image 0.01 M, the driver's
  submit 0.47 M and `Shell::draw` 4.2 to 4.6 M.
- `Shell::draw` at Home: the pages 3.2 to 3.6 M (Home's grid of 12 tiles, `ui::TilePainter`
  tessellating each tile's soft shadow, gradient chrome and text on the CPU every frame), the top
  bar 0.49 M, the hints 0.20 M, the dock's glass 0.16 M, the clock bar 0.10 M, the ground 0.03 M.

The whole picture is rebuilt every vblank though none of it changed.

## Next

Draw only what changed: a frame whose inputs are the last frame's is not drawn again, and a tile
whose look did not change is not tessellated again.

A tile whose look did not change is no longer tessellated again: plan 271 step 1 (2026-12-10,
`docs/plans/draw-on-change.md`), Home idle 34.60 M to 3.70 M per pass at p50 on Fedora at
1920x1080.

Frames are skipped since 2026-12-16 (72f778776 to 8e11fd366): on Fedora a still Settings or game's
page draws none, and Home draws only its turning focus ring, 0.50 G instructions in 10 s. The hidden
window under a game in a shared Gamescope is gone with that path (7a6fa62f5).

## Measured on the Ally again (2026-12-23)

The player's openSU (0.7.2-619) out of a game for 74 minutes: 509 568 passes of which 15 342 drew,
p50 0.16 M instructions a pass, 97.7 G in all, which is 22 M a second against the 647 M first
measured there. A still screen draws nothing.
