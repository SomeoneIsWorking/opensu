---
id: 118
title: A Godot game is drawn at twice its size
status: resolved
created: 2026-12-01
updated: 2026-12-01
---

# A Godot game is drawn at twice its size

Reported by the player (2026-12-01, device not stated):

A Godot game shows at double size, so only the top left quarter of the screen is visible.

The game is an AppImage added to the library (own-games.md).

Cause (found by the Godot fork's agent): the Godot fork's X11 `show_window` took a maximized
window to be the screen's size, and Gamescope, which offers no `_NET_WM_STATE_MAXIMIZED_*`, never
resized it from 1280x720. Fixed in the fork (SomeoneIsWorking/godot cb78e79931), released with the game's
next version. From openSU on the Ally (2026-12-01) its window is 1920x1080 at 0,0 and the whole
menu shows.
