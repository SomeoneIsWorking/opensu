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

Reported on the phone (HONOR 600, openSU 0.7.2-866, Wine for Android 11.22-3 with the fixes of 11.22-5) on 2026-12-25: the
loading screen runs badly, and a level is not bad but not as smooth as it should be.

The aim, as the user put it the same day: no frame rate is the goal, and neither is this game. The compatibility layer
(Wine, DXVK, FEX, the way a picture reaches the screen) is to cost as little as it can for every game; Zuma is where it is
measured. A cause found here is fixed in the layer that has it, never with a setting for one game. Frame generation to
the screen's 120 Hz comes on top.

## The loading screen (2026-12-25)

Two parts, the frame rate and how long it lasts.

- While its loader runs the game draws at most 20 times a second, on any machine: `popcapgame1.exe` at 0x684638 adds 35 ms
  and the frame's own time, counted as at least 15 ms, to the time of the next draw. The MatePad and Fedora (DXVK's
  counter) both show 20.0; once the loader is done the same screen runs at 84 to 100 on Fedora. So the first
  note here, that calls to Wine's server made the 20, was wrong: the faster calls (wine-android plan 0026) left it at 50.0 ms.
- The loader takes about 70 s on the MatePad and about 10 s on Fedora. That is the part the layer can shorten: the time is the translated
  image decoder (mostly 16-bit whole-number work and what x86's memory order costs on HiSilicon cores; the faster x87 of
  wine-android plan 0025 took 3 % off it).

The user says that the game has no limit of 20 fps. That holds for the game, which runs at 100; the 20 is only while it loads.

To do: frame times and each thread's share while a level plays, then the cause in a small program (`perf-units`).
