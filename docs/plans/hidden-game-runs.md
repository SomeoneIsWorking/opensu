---
id: 127
title: Running a game hidden, for checks
status: done
created: 2026-12-01
---

# Running a game hidden, for checks

Asked by the player (2026-12-01, Fedora), after I said a fumarole game could not be run on this
PC without a window on the desktop:

> "there's no hidden-window way to do it on this PC" you can fix this I think

A maintainer tool launches one library game the way the player would, with nothing reaching the
desktop: Painted Wall `--hidden` as the only client of a headless Gamescope (the pattern the keyboard
and remote-play checks already use), the game started through `/game/launch`, Gamescope's own
composited screenshot taken after a wait, the game closed and the run ended by PID. Proven when a
fumarole Windows game here shows its menu in the screenshot and nothing appears on the desktop.

Built as `uv run --frozen python -m tools.game_run <game id> [--wait S]`. Shown with Zuma Deluxe
(`steam:3330`, fumarole's Windows build): Wine ran it inside the headless Gamescope, the capture
in `scratch/game-run/steam-3330.png` is the game's own window, the game was closed through
`/game/close`, and nothing was shown on the desktop. Zuma itself stops on a DirectX error there
(fumarole `docs/issues/zuma-requires-directx.md`).
