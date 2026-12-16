---
id: 324
title: Run more than one game at a time, Wine games side by side in one prefix
status: planned
created: 2026-12-16
---

# Run more than one game at a time

Asked by the player (2026-12-16, Fedora): openSU should become able to run several games at once,
including Wine games sharing the one prefix. Today `src/app/game_launch.*` owns a single launch and
stopping a Wine game runs `wineserver -k` on its prefix, which would end any other game there.
fumarole's side is its plan `docs/plans/concurrent-games-one-prefix.md`.

## Design

- `GameLaunch` holds a set of running launches, each with its own containment (scope, keeper, Job
  Object, process group), and every reader of "the running game" asks for the game in front or a
  game by id instead.
- A Wine prefix gets one owner per prefix: its wineserver and wineboot processes run in a prefix
  scope started before the first game, so a game's scope holds only that game's processes.
  Stopping a game stops its scope; `wineserver -k` runs when the last game in the prefix ends.
- Per-process Steam state (the ActiveProcess key) is answered per game by fumarole, not raced
  through the shared registry.
- Now playing (308) lists every running game here, the Guide's Close and the stage's front game
  follow the chosen one, and hosting stays one game per guest.

## Progress

Not started.
