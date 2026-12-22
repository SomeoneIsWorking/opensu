---
id: 270
title: An idle shell on its home screen keeps a quarter of a core busy
status: resolved
created: 2026-12-09
updated: 2026-12-22
---

# An idle shell on its home screen keeps a quarter of a core busy

Seen 2026-12-09 on Fedora (found by the fedora agent, not the player): the installed openSU,
started by this agent at 16:44 the day before and left on the home screen with no game and no
input, averaged 29.5% of a core over 8.4 hours. `top -H` over 3 s put 23.6% on the main thread;
the audio thread was 0.3% and the stage's headless Gamescope (3840x2160 at 60 Hz) 2.3%.

The player, 2026-12-09 09:41 (Fedora): it uses resources when idle because the work keeps being
undermined. The frame loop has drawn every display refresh since the shell's first
frame loop; no commit ever made it wait when idle (`git log -S SDL_WaitEvent` finds none).

Expected: a shell nobody uses does next to no work; the home screen redraws only when something on
it changes.

## Measured

The installed app on Fedora, the home screen idle 30 s after start, then the main thread over 10 s
(`perf stat -e instructions:u -t`): 22.47 G user instructions, 3.31 s of CPU. The frame loop
(`app/shell_app.cpp`) presents every display refresh and `ShellWindow::present` draws the whole
shell each time, whether or not anything on it changed. A 10 s profile (`perf record -F 499`):

- drawing about 45%: tile chrome tessellated on the CPU each frame (`ui::strokeSoft`, `ui::mix`,
  `Mesh::triangle`, `TilePainter::paintChrome`'s colour callbacks, `gpu2d::Canvas::mesh`) and
  radv recording;
- `GiveawaysController::service` rebuilding the offer list every frame, matching each offer
  against the whole library (`giveaways::owned`, `library::titleKey`), about 3%.

## Fixed so far

`GiveawaysController::service` rebuilds the list only when the board changed or a new second
began. Main thread over 10 s idle: 21.34 G and 21.32 G user instructions over two runs (0.1%
spread), from 22.47 G: about 5% less.

## The user, 2026-12-10, Fedora

openSU kept being reported as having no performance issue. Measured the same day on Fedora, openSU started
for remote play: 8.4% of a core for the shell over 5 s (top), 8 min 16 s of CPU in 86 min.

## Step 1 of plan 271 (2026-12-10)

The tiles but the focused one stay in a kept layer: an idle home screen's pass fell from 34.60 M to
3.70 M user instructions at p50 (hidden run at 1920x1080, two runs each, spread 0.15% and 2%;
`docs/plans/draw-on-change.md`, "Step 1 as built").

## Step 2a of plan 271 (2026-12-10)

The ground and the focused tile's body stay in kept layers too, and the ring's band is coloured
once per point: an idle home pass fell from 3.70 M to 1.90 M at p50 (same recipe, two runs, spread
1.5%; "Step 2a as built").

## Step 2b of plan 271 (2026-12-10)

The top bar, the corner hints and the dock stay in kept layers over their own areas (gpu2d's area
layer): an idle home pass fell from 1.90 M to 0.94 M at p50, and the 40 s run's total from 10.69 G
to 6.71 G (same recipe, two runs, spread 0.5% and 2%; "Step 2b as built").

## Resolved (2026-12-16)

Cause: the frame loop drew the whole shell every display refresh whether or not anything changed.
Plan 271 (72f778776, ab4629079, 4a9d3b47e, 8e11fd366) draws a frame only when it would differ from
the last one and lays out nothing on a still screen. Shown on Fedora: idle Settings and a game's page
drew no frame in 10 s; Home draws only its turning focus ring, 0.50 G instructions in 10 s against
21.3 G. Left alone for five minutes on a desktop, the loop rests altogether
([renders-while-screen-off](renders-while-screen-off.md)).
