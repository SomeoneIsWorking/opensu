---
id: 490
title: The game stage keeps the size openSU started with
status: open
symptom: with a TV connected after openSU started, games draw at the handheld's size and the TV shows them enlarged
state_items: [S057]
tags: [gamescope, display, ally]
created: 2026-12-23
updated: 2026-12-23
---

Seen on the ROG Ally on 2026-12-23: the TV was at 3840 x 2160 while the stage stayed at 1920 x 1080 at 120 Hz.

## Cause

`src/session/game_stage.cpp` takes the size once, when openSU starts, and nothing tells the stage's Gamescope of a
display that comes later.
