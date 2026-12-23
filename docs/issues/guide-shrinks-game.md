---
id: 1
title: Guide shrinks the running game
status: resolved
created: 2026-10-08
updated: 2026-12-23
---

# Guide shrinks the running game

Status: resolved.

Observed (user, real session, Cuphead): after Steam's "Game already running" dialog was
closed, pressing Guide opened the menu and the game drew small at the top-left of the
screen.

Expected: the game keeps filling the screen under the menu.

Tried: Cuphead at 3840x2160 in a headless Gamescope with the user's arguments
(`-W 3840 -H 2160 -w 3840 -h 2160 -r 60 -f`), Guide opened and closed. The game window
stayed 3840x2160 and focused (`GAMESCOPE_FOCUSED_WINDOW`) throughout. Headless Gamescope
screenshots (`GAMESCOPECTRL_REQUEST_SCREENSHOT`) came back black, so the composite itself
was not seen; that request saves the base plane to `/tmp/gamescope.png`, while
`gamescope_control` `take_screenshot` with `full_composition` to a chosen path shows the headless
composite (`docs/issues/overlay-blacks-out-game.md`).

What the Guide did then: `session/gamescope_overlay.cpp:setShown` set `_NET_WM_WINDOW_OPACITY`
and `STEAM_INPUT_FOCUS` on openSU's own window; it touched no game window. That overlay was removed
2026-12-03 (7a6fa62f5): the game is drawn from the stage's picture, so the leads below need checking
against the stage.

Leads:
- The run that showed it had a second, failed `-applaunch` and a Steam dialog in focus
  first; the launch fix removes that sequence, so it may not recur.
- Gamescope draws an unfocused or non-fullscreen surface at its own size from the
  top-left. Check `GAMESCOPE_FOCUSABLE_WINDOWS`/`GAMESCOPE_FOCUSED_WINDOW` and the game
  window's geometry at the moment it is small, on the real display.

## Closed (2026-12-23)

Never reproduced, and what the Guide did to the windows then is gone: the game now runs on a stage of its own and its
picture is drawn under the menu. On a hidden run's stage a full-screen game keeps its size and place while the Guide
menu, its chord list and Quick settings are over it.
