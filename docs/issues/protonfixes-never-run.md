---
id: 405
title: Games under GE-Proton get none of umu's per-game fixes
status: resolved
symptom: a Windows game that needs a protonfix runs as if it had none
state_items: []
tags: [wine, proton]
created: 2026-12-22
updated: 2026-12-23
---

# Games under GE-Proton get none of umu's per-game fixes

Found 2026-12-22 (Fedora) reading GE-Proton11-19 for plan 375; no game has been reported for it.

## Cause

`src/library/wine.cpp:protonEnvironment` sets `PROTON_VERB=run`, since the default verb waits for the
prefix's wineserver to exit and a second game would never start (324). GE-Proton's
`protonfixes/__init__.py` and `utilities.py` act only under `waitforexitandrun`, so the fixes picked by
the `GAMEID` openSU passes are never applied, for openSU's own prefixes and fumarole's alike. The
runs' logs say so: `ProtonFixes WARN: Skipping fix execution. Execution conditions are not satisfied.`

## Fix

2026-12-22: done for openSU's own Wine build (`src/library/game_fixes.cpp`): environment, DLL orders, cores and
arguments at each start, verbs and registry entries once in the prefix. A fix that copies files, edits a
config or swaps the program is applied in part and the log names what is left.

2026-12-23: done for GE-Proton through umu, and for fumarole's games under both runners
(`library/wine.cpp:applyFix`). openSU ships the fixes as data (`assets/game-fixes.json`), so what a
launch needs is set at every launch. What belongs in the prefix is left to GE-Proton's own code: one
`umu-run cmd /c exit` under the verb it asks for, before the prefix's session starts and with no other game
in it, once a prefix and again when the fix's data changes or a verb failed. A Steam game or an added one
gets Steam's fix by its app id, which umu's own launch never looked at. Every Epic game has a fix (the
Visual C++ runtime), so the first one in a prefix waits for that download.

Shown 2026-12-23 (Fedora, a hidden openSU on a copy of the player's prefix, GE-Proton11-19): Nuclear Throne
(Epic) gets the store's fix. GE-Proton's own code ran it once before the session, "Checking if winetricks
vcrun2022 is installed" and no failure, `umu-0.proton` was left in the prefix, and the game played. A game with a
fix of its own was not run.
