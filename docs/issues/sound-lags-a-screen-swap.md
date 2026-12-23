---
id: 516
title: openSU's own sound follows a swapped screen up to ten seconds late
status: resolved
symptom: after Swap screens, or a dark TV lit again, openSU's sounds play on the other output for up to 10 s
state_items: []
tags: [audio, screens, ally]
created: 2026-12-24
updated: 2026-12-24
---

# openSU's own sound follows a swapped screen up to ten seconds late

Seen 2026-12-24 proving Swap screens ([502](../plans/tap-the-dark-screen-to-switch.md)) on the ROG Ally with 0.7.2-766:
back on the TV, `sound follows the screen DP-2` came 10 s after the move.

Cause: `app/screen_sound.cpp` `ScreenSound::poll` read the shown screen every 10 s whatever happened, and a TV's sink
appears only some seconds after its picture, so the first read after a move could find none.

Fix: a swap (`screenSwapped`) and a screen lit again have it read each second for 12 s.

A game's sound needs no help: a silent stream started as openSU starts a game (`PIPEWIRE_NODE`, `PULSE_SINK` naming the
TV) moved to the speakers and back with the picture, and one on the system default moved to the TV.
