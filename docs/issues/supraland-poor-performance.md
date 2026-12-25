---
id: 392
title: Supraland runs poorly
status: investigating
created: 2026-12-21
---

# Supraland runs poorly

Reported 2026-12-21 (device not named, likely the Ally): Supraland has performance problems, like
I Am Fish (issue 384) and Hello Neighbor.

It is an Unreal Engine 4 game (`Engine/` beside its folder), so unity-tune cannot reach it.

## Measured on the Ally, 2026-12-25

Hidden, 1920x1080, a fresh prefix with the settings the game picks itself, GE-Proton11-19, 18 W in all:

- In the title menu 45 frames a second (22.4 ms, steady).
- In the first house, walking and looking around: 29 a second (33.3 ms at the middle, 55 ms at the 99th percent).
- The graphics chip is busy 99 % of the time at 1310 MHz: it is the limit. The game's own threads use about three
  cores beside it (the render thread waits by spinning), which take their share of the same 18 W.

Run again with hello-neighbor's `gameperf` on the Ally: Play at 960,630, the first New Game at 970,432, 30 s, Return, Space.

Next: what each pass of a frame costs (`perf-units`), then the passes whose work does not show.
