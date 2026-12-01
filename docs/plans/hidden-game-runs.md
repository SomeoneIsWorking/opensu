# Running a game hidden, for checks

Status: planned.

Asked by the player (2026-12-01, Fedora), after I said a fumarole game could not be run on this
PC without a window on the desktop:

> "there's no hidden-window way to do it on this PC" you can fix this I think

A maintainer tool launches one library game the way the player would, with nothing reaching the
desktop: openSU `--hidden` as the only client of a headless Gamescope (the pattern the keyboard
and remote-play checks already use), the game started through `/game/launch`, Gamescope's own
composited screenshot taken after a wait, the game closed and the run ended by PID. Proven when a
fumarole Windows game here shows its menu in the screenshot and nothing appears on the desktop.
