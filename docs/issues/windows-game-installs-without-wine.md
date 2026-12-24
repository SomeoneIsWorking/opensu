---
id: 533
title: A Windows game installs on a device with no Wine, then cannot start
status: investigating
symptom: "Play says: cannot start, no Wine or Proton is installed, after the game was downloaded"
state_items: [S077]
tags: [android, wine, install, first-run]
created: 2026-12-24
updated: 2026-12-24
---

# A Windows game installs on a device with no Wine, then cannot start

Reported on the HONOR 600 on 2026-12-24: Zuma's Revenge downloaded in full, and Play then said that no Wine or Proton is
installed. This has to work out of the box: Install on a Windows game where no Wine is present offers the Wine download
first, before any of the game is downloaded, and goes on to the game once Wine is there.

Also needed: wine-android has no published release, so openSU on Android has no Wine to download at all.
