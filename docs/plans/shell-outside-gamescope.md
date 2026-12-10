---
id: 194
title: openSU's own window outside Gamescope
status: done
created: 2026-12-03
---

# openSU's own window outside Gamescope

Asked 2026-12-03 (Fedora desktop), after the nested Gamescope was found holding the menus to 30 fps
([nested-gamescope-pacing](../issues/nested-gamescope-pacing.md)) and drawing a huge, blurry cursor
([cursor-huge-and-blurry](../issues/cursor-huge-and-blurry.md)): openSU itself should not run in Gamescope at all, and if Session Mode needs it, a way must be found there too

## Status

Built 2026-12-03. On a desktop openSU runs as a fullscreen window of the desktop's own
(`app::GamescopeShellSession` with no compositor around it; `runInOwnSession` only for a login
session); games and Steam stay on the headless stage, and the window hides with `SDL_HideWindow`.
On the Ally's 60 Hz TV the shell's worst frame each second read 17.3-18.2 ms while stepping Home,
against 33 ms nested; Tomba! showed in the window with the Guide over it and closed back to Home.

Session Mode keeps Gamescope, top level on the seat: a login session needs a compositor to own the
screen, and Gamescope is that compositor there, not a window nested in another, so neither the
paired frames nor the scaled cursor apply.

## Asked for

- openSU's own window does not run inside Gamescope.
- Where Session Mode depends on it, find what Session Mode does instead.
