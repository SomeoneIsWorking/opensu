---
id: 202
title: Launch options for a game
status: in-progress
created: 2026-12-03
updated: 2026-12-23
---

# Launch options for a game

Asked 2026-12-03 (Fedora desktop): there are no command-line or launch options anywhere

Asked 2026-12-03 (Fedora desktop): no support for games with several start routes, such as Play Game or Open Settings, as Sonic Adventure has

## To build

- A game's command line options (launch options), set per game and passed to the game when it
  starts, whatever launches it (Steam, fumarole, Wine, Epic, GOG, an own game, an emulator).
- A game with several ways to start (Steam's launch options such as Play Game and Open Settings,
  as Sonic Adventure has) offers each of them, not only the first.

## Status

2026-12-23: launch options are built (`library/launch_options.*`, a row under Compatibility), with Steam's
%command% form. Shown in a hidden run on Fedora: an added game set to `OPT_X=7 %command% -windowed "two
words"` got both arguments and the variable. Left: a game's several start routes (Play Game, Open Settings).
Epic and own games start one program and have none; Steam's come with its own launch question; fumarole must
list a game's launch entries and take the picked one, and GOG's play tasks must be read from
`goggame-<id>.info`.
