---
id: 533
title: A Windows game installs on a device with no Wine, then cannot start
status: resolved
symptom: "Play says: cannot start, no Wine or Proton is installed, after the game was downloaded"
state_items: [S077]
tags: [android, wine, install, first-run]
created: 2026-12-24
updated: 2026-12-25
---

# A Windows game installs on a device with no Wine, then cannot start

Reported on the HONOR 600 on 2026-12-24: Zuma's Revenge downloaded in full, and Play then said that no Wine or Proton is
installed. This has to work out of the box: Install on a Windows game where no Wine is present offers the Wine download
first, before any of the game is downloaded, and goes on to the game once Wine is there.

## Cause

`Installs` never looked for a runner: `wine::prepare` found it missing at Play. wine-android also had no published
release, so openSU on Android had no Wine to download.

## Fix

- The install dialog of a Windows game without Wine offers "Get Wine and install". `Installs` fetches Wine first and
  holds the game in its queue until Wine is here (`wineReady`); without Wine the install ends failed and says why. An
  install a paired openSU asks for goes the same way.
- Play on an installed game without Wine offers to download it (`PanelFlow::offerWine`).
- wine-android 11.22-2 is published (2026-12-24), and a bare run of it on the HONOR 600 and the MatePad makes a prefix,
  runs a program and ends.
- Seen on the MatePad on 2026-12-25 with its Wine set aside: Play on Zuma's Revenge offers "Get Wine". openSU had begun
  that download by itself a moment before, so Get Wine answered "Wait for the current Wine download or test to finish".
  `WineRunners::fetch` now makes a check that runs already the player's, and the card with its progress opens.
- Seen on the MatePad on 2026-12-25 with 0.7.2-925 and no Wine: Play on Zuma's Revenge opens the card with Wine's progress. Install on
  Baba Is You asks "Get Wine and install", the game waited behind Wine, and both were installed.
- Seen on the phone on 2026-12-25 (0.7.2-935) with its Wine set aside: Play on Zuma's Revenge opens the card with Wine's progress,
  Install on Baba Is You asks "Get Wine and install", and openSU downloaded the published 11.22-5 and installed both.
