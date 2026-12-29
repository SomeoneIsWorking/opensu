---
id: 625
title: Quick settings lags badly on its second tab over a running GBA game
status: resolved
symptom: Over Kirby & The Amazing Mirror, Quick settings starts lagging heavily once its second tab is opened
state_items: []
tags: [performance, quick-settings, libretro]
created: 2026-12-29
updated: 2026-12-29
---

# Quick settings lags badly on its second tab over a running GBA game

Reported 2026-12-29 on the Ally: with Kirby & The Amazing Mirror running, Quick settings was opened, then its second tab
(the Game tab), and from there the panel lagged heavily.

It lags at each move from one row to another, seems to be libretro games only, and is worst in Core options (2026-12-29).

## Cause

`src/app/layered_settings.cpp:LayeredSettings::coreOptionsOf` asks the running game's runner for its status and its whole list
of core options over HTTP, and waits, each time a schema is made. The Game tab and its pages make several for each frame
(`LayeredEditor::revision` and `EditorPages::moreIn` make the details page's rows, and each game's Game settings line makes
two). The Ally's log of that session: 1.4 million instructions for the usual pass, 90 million for the worst hundredth.

## Fix

`RetroSession::optionDefinitions` asks the runner once in a launch and keeps the answer; `retro_session_test` counts the
requests. A shader's parameters are read from its files again only when the shader or its file changes, and the Game tab makes
the details page's rows once for a list, not once for each category. How it feels over a game on the Ally is for the player to
say; the log's "shell loop in game, on the stage" line has the cost.
