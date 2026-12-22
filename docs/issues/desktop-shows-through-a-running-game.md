---
id: 395
title: The desktop shows through openSU while a game runs
status: resolved
symptom: Playing Final Fantasy Adventure in standalone mGBA, openSU's window shows the desktop instead of the game
created: 2026-12-22
updated: 2026-12-22
---

# The desktop shows through openSU while a game runs

Reported 2026-12-22 (Fedora desktop): openSU showed the desktop, which it must never do. Whatever parts of its window
are see-through, nothing outside openSU may be seen through them.

Seen: Final Fantasy Adventure in the downloaded mGBA 0.10.5 ran and was drawn on the stage (a `gamescopectl screenshot`
of it shows the title screen), while openSU's window showed the desktop.

Reported again the same day, starting Nebula Reset on the build without the fix (0.7.2-385): the desktop showed between
the loading screen and the game. That is cause 1.

## Causes

1. `src/ui/shell.cpp:Shell::draw` clears to transparent and, in game with no picture, draws nothing. That is right only
   where a compositor shows the game below the window; on a desktop the desktop is below it.
2. `src/steamcompmgr.cpp:paint_pipewire` (the Gamescope fork) sends a frame only when the main surface of the focused
   window commits. mGBA on Wayland draws its game in a subsurface, whose commits are not counted.
3. `src/session/compositor_session.cpp` puts Qt programs on Xwayland for the login session only, so on the desktop's
   stage mGBA runs on Wayland, with its title bar and in a window.

The one frame the main surface's first commit should have sent did not show either; why is not known.

## Fix

- `Shell::setGameBelow`: only where a compositor draws the game below the window is it cleared to transparent. On a
  stage it is opaque, and shows openSU's ground until the game's picture arrives.
- The fork counts subsurface and popup commits, so each sends a frame.
- `display::GameDisplay::environment` gives every program on a stage `QT_QPA_PLATFORM=xcb;wayland`.

Seen 2026-12-22 on Fedora (0.7.2-465): Final Fantasy Adventure in the downloaded mGBA shows its title screen in
openSU's window, which is opaque from the launch on.
