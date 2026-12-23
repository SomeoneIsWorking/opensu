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

## To do

The default verb cannot come back while games share a prefix. [Plan 375](../plans/proton-without-umu.md)
has openSU apply the fixes itself, prefix changes once and the rest at launch; that covers this for
its own build. Until then a game that needs a fix lacks it.

2026-12-22: done for openSU's own Wine build (`src/library/game_fixes.cpp`): environment, DLL orders, cores and
arguments at each start, verbs and registry entries once in the prefix. A fix that copies files, edits a
config or swaps the program is applied in part and the log names what is left. GE-Proton through umu still
gets none, and neither do fumarole's games.

2026-12-23: resolved for what openSU runs. Its own Wine build is the default and applies the fixes itself;
GE-Proton stays selectable through umu, where PROTON_VERB=run keeps them off by design, and a game that needs
a fix is run on the own build.
