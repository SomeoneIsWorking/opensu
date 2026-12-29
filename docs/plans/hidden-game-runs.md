---
id: 127
title: Running a game hidden, for checks
status: done
created: 2026-12-01
---

# Running a game hidden, for checks

Asked by the player (2026-12-01, Fedora), after I said a fumarole game could not be run on this
PC without a window on the desktop:

the player thinks the missing hidden-window way on this PC can be fixed.

A maintainer tool launches one library game the way the player would, with nothing reaching the
desktop: openSU `--hidden` as the only client of a headless Gamescope (the pattern the keyboard
and remote-play checks already use), the game started through `/game/launch`, Gamescope's own
composited screenshot taken after a wait, the game closed and the run ended by PID. Proven when a
fumarole Windows game here shows its menu in the screenshot and nothing appears on the desktop.

Built as `uv run --frozen python -m tools.game_run <game id> [--wait S]`. Shown with Zuma Deluxe
(`steam:3330`, fumarole's Windows build): Wine ran it inside the headless Gamescope, the capture
in `scratch/game-run/steam-3330.png` is the game's own window, the game was closed through
`/game/close`, and nothing was shown on the desktop. Zuma itself stops on a DirectX error there
(fumarole `docs/issues/zuma-requires-directx.md`).

2026-12-22: `--copy` runs on a copy of the prefixes and config, so a run changes nothing of the player's. Its
sound was meant for a sink nobody hears but played on the TV: `src/app/shell_app.cpp:ShellApp::launch` gave every
game the shown screen's sound over what the run asked for. A hidden run no longer does.

2026-12-23: a `--copy` run has an empty home of its own inside the copy. Until then a prefix Wine made in the run
could link to the player's own Documents and Downloads. Shown with Flashback: every process of the run had that home, and
no link in its prefix left the copy.

2026-12-23: a run on the player's own home is silent too, as a copy's was: its sound goes to the sink nobody hears.
Shown with I Am Fish, whose streams stood on that sink alone.

2026-12-23: `--copy` takes a Steam game of fumarole's as well, so a run cannot touch its prefix or saves. The copy
holds fumarole's prefix with the links into the player's home cut, and the game; the Steam sign-in is the
player's own, read in place, and nothing is uploaded to Steam's cloud. `--fumarole` names another build of it.
Shown with I Am Fish and Snakebird. Every such run signs in to Steam several times: after about 110 sign-ins in
half an hour Steam refused the next ones (EResult 5), and still did 16 minutes later, with a stored sign-in
that is unchanged and valid until May 2027. The next try, 80 minutes
later, was accepted: it is a limit that lifts (fumarole issue 17). Such runs stay few and spaced: each makes four sign-ins, one as openSU starts and three for the game.

2026-12-23: `--hidden --stage` gives a run the stage an ordinary run has. Without it the pads cannot be a game's mouse
and the shell shows no picture of the game, as both go through the stage. Shown with Hello Neighbor on a stage inside
the run's own headless Gamescope: R1 mapped as the left button is logged as pressed and let go through the stage's input.

2026-12-29: `--copy` is gone, and no run copies a game or a prefix. Every run reads them where they are with its writes
kept apart (`tools/game_run/apart.py`, issue 607), which also covers what `--copy` was for: the player's saves, prefixes
and settings stay as they were.
