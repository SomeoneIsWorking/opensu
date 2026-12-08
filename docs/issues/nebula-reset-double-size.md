---
id: 118
title: Nebula Reset is drawn at twice its size
status: resolved
created: 2026-12-01
updated: 2026-12-01
---

# Nebula Reset is drawn at twice its size

Reported by the player (2026-12-01, device not stated):

> Nebula Reset also shows x2 size meaning only the top left quarter of the screen is visible

Nebula Reset is the AppImage `~/AppImages/nebula-reset.appimage` added to the library (own-games.md).

Cause (the godot agent, nebula-reset T279): the Godot fork's X11 `show_window` took a maximized
window to be the screen's size, and Gamescope, which offers no `_NET_WM_STATE_MAXIMIZED_*`, never
resized it from 1280x720. Fixed in the fork (SomeoneIsWorking/godot cb78e79931), released as Nebula
Reset v0.63.1. From Painted Wall on the Ally (2026-12-01) its window is 1920x1080 at 0,0 and the whole
menu shows.
