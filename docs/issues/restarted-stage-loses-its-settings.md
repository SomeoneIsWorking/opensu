---
id: 510
title: A stage that restarts has lost what openSU set on it
status: resolved
symptom: after the stage came back a game runs at the screen's full size, without its upscaling or frame generation
created: 2026-12-23
updated: 2026-12-23
---

# A stage that restarts has lost what openSU set on it

openSU sets Steam's windows hidden, frame generation, the games' screen size, the upscaling, whether windows keep their
size and the window held in front as properties on the stage's root. A restarted Gamescope has none of them, and openSU
did not set them again.

Shown 2026-12-23 on Fedora (0.7.2-757) with `--hidden --stage`: a game at 50% resolution with FSR had the root at
1920x1080 with `GAMESCOPE_NEW_SCALING_FILTER` 2. After the run's own stage scope was stopped under it, the stage came
back by the same name at 3840x2160 with no property set.

Cause: each owner sets a property only when its value changes (`GamePresentation`'s `LastWritten`, `IntegrationSwitch`,
`StageFront`'s `front_`), and `session::RootProperties`, which opened its connection again, did not know what had been
set over the last one.

Fix: `RootProperties` keeps the last value of each property and sets them all, in their order, on a connection it opened
again. Its owners on the stage call `flush` each turn of the loop, so a stage that came back has them before a game is
started there. A window id is worth nothing on another stage: `GameDisplay::run` says which start of the stage it is, and
`StageFront` forgets the windows, the player's picks and what it held when that changes, then names the window anew.

Everything that uses `RootProperties`: `SteamWindowHiding`, `GamescopePresentation` and `StageFront` are on the stage. The
night light and the session's screens are on the login session's own Gamescope, which openSU ends with.

Checked by `tests/session/stage_return_test.cpp`: the returned stage is told each property once, the generator's start
last, and the browser's new window, never the old one, is held in front.

Shown 2026-12-24 in the same run with the fix: the returned stage was at 1920x1080 with the filter, the sharpness and
Steam's property as before, and with a second game started there that one's window was held in front. Not run in the
product: frame generation, as the run had no `Lossless.dll`; the test covers what is sent.
