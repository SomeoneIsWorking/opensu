---
id: 300
title: A hidden host never saw the test game start, so its stream was held black
status: resolved
created: 2026-12-15
updated: 2026-12-15
---

# A hidden host never saw the test game start, so its stream was held black

Found 2026-12-15 (Fedora) while proving guest scaling ([284](fsr-sharpness-not-found.md)).

## Reproduce

A hidden host openSU inside a 640x360 headless Gamescope, an own game that runs
`ffplay -fs` on a still (SDL's X11 driver, on Gamescope's Xwayland), a hidden guest paired with it
launching the game (`scratch/fsr/filters.py`).

- Observed: the host's launch never logs `is running` or `shows a window`; its `/state` stays at
  `launching: true`, `inGame: false`. `RemotePlay` holds the hosted video until the game shows
  (`held = forGuest && !shown_`, `shown` being `LaunchMailbox::gameRunning`), so the host never
  opens an encoder and the guest gets no video packet (`codec=none decoded=0`) the whole minute.
- Expected: the game's window is recognized within a second of mapping, and the guest sees it.

## Cause

Not a product defect. `launch::Handoff::awaitScopeWindow` tells a started game from a launcher
still waiting by its window in the session's window list, or by its process hint. A hidden run has
no window list (`openShellSession` gives no session with `--hidden`), so only the hint is left, and
the test's game was a script named `show.sh` (its hint) that `exec`'d into `ffplay`, leaving no
process with that name. Gamescope itself had the window right: `GAMESCOPE_FOCUSABLE_WINDOWS` listed
ffplay's window with ffplay's pid, the scope's only member. A shown openSU watches that list
(`session::GamescopeWindows`), so a player's game, Steam or a store game, is recognized there as
before; nothing in the product changed.

The earlier note that this harness streamed at 13:58Z was wrong: that run's guest also decoded no
picture. The hold until the game shows (4de6eb73, 2026-11-06) was in both builds.

## Resolved

The test's game keeps its script running (no `exec`), so its hint finds it: the hidden host logged
`Sharp Test is running` and `shows a window` 0.1 s after start and the guest decoded hevc 600x360
([284](fsr-sharpness-not-found.md)).
