---
id: 202
title: Launch options for a game
status: done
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
words"` got both arguments and the variable.

The several ways to start (`Game::routes`): openSU asks at each start, the usual one first
(`app/game_launch.cpp:pickRoute`), as Steam does. Steam's come from fumarole, which lists what Steam asks for
and starts the one picked (its plan 29); GOG's are the play tasks of `goggame-<id>.info` that start a program.
Steam's own client asks itself, brought to openSU's screen (issue 385). Epic and added games name one program
and have none.

Shown 2026-12-23 in a hidden run on Fedora with a stand-in fumarole: a game with two options asked first, and
the second one started it with `launch 504230 --option 3`. The real fumarole lists more than one for Hades and
Slay the Spire on that machine.
