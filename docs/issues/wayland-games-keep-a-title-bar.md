---
id: 668
title: A Wayland game in full screen has a title bar over its picture
status: resolved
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

## Fix

Gamescope fork 1270f7e5: a window that asks for full screen gets it at the screen's size, and one that goes back to a window picks its
own size. Every window that asks about its frame (`xdg-decoration`) hears that the compositor draws it, and Gamescope draws none, so
windowed Wayland games have no title bar either.

Shown with the SDL program in a headless Gamescope: 1920x1032 with the bar before, 1920x1080 without it after, in full screen, in a window
and switching between the two. A game that picks a mode of another shape comes out stretched: SDL's own default on Wayland
(`SDL_HINT_VIDEO_WAYLAND_MODE_SCALING`).
