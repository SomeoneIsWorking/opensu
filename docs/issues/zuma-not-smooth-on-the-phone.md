---
id: 548
title: Zuma's Revenge is not smooth on the phone
status: investigating
symptom: the loading screen's frame rate is poor; in a level it is playable but could be smoother
state_items: []
tags: [android, wine, performance]
created: 2026-12-25
updated: 2026-12-25
---

Reported on the phone (HONOR 600, openSU 0.7.2-866, Wine for Android 11.22-3 with the fixes of 11.22-4) on 2026-12-25: the
loading screen runs badly, and a level is not bad but not as smooth as it should be.

The aim, as the user put it the same day: no frame rate is the goal, and neither is this game. The compatibility layer
(Wine, DXVK, FEX, the way a picture reaches the screen) is to cost as little as it can for every game; Zuma is where it is
measured. A cause found here is fixed in the layer that has it, never with a setting for one game. Frame generation to
the screen's 120 Hz comes on top.

To do: frame times and each thread's share while a level plays, then the cause in a small program (`perf-units`).
