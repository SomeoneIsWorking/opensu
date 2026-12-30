---
id: 668
title: A Wayland game in full screen has a title bar over its picture
status: investigating
symptom: a title bar on top of a game that asked for full screen, its picture 48 lines short
state_items: []
tags: [gamescope, wayland, session]
created: 2026-12-31
updated: 2026-12-31
---

# A Wayland game in full screen has a title bar over its picture

Seen by the user on the ROG Ally with Sparks of Hope: Revamped, started from its openSU entry; to be fixed in openSU rather than in the
game. Reproduced on Fedora by the game's agent with a small SDL program: the window asks for full screen and gets 1920x1032 of
1920x1080, the rest a title bar the program's own library draws.

## Cause

`wlserver.cpp` of the Gamescope fork never answered `xdg_toplevel.set_fullscreen`: a window was only told it is maximized. Gamescope also
offered no `xdg-decoration`, so a window had to take it that it draws its own frame.
