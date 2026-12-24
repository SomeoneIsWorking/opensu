---
id: 525
title: Hades cannot be installed or played on the tablet itself, and its page does not say so
status: investigating
symptom: on the Android tablet a Windows game's page offers only "Play on fedora"; there is no Install and no word that the tablet cannot hold the game
state_items: [S052]
tags: [android, wine, steam, details]
created: 2026-12-24
updated: 2026-12-24
---

# Hades cannot be installed or played on the tablet itself, and its page does not say so

Reported by the user on 2026-12-24 on the MatePad: they went to play Hades there and found it neither installed nor
offered for install.

What the page showed: "On fedora", status Installed, and "Play on fedora: Steam · fumarole". The 217 games of the
tablet's library are the paired PC's, for streaming. The "Installed" is the PC's.

Cause: openSU on Android has no way to run a Windows game. The engine for it exists (wine-android: Wine, FEX and DXVK; Hades
runs at about 55 fps at 1080p in its first room) but only in a test app of its own. That is plan 82, parts 3 and 4,
which now come before more speed for Hades.

To do:
- Plan 82: install and play on the tablet from the game's page.
- Until a game can be installed there, "Installed" on a paired device's game says where ("Installed on fedora").
