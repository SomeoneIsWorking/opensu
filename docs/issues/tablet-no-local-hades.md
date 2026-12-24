---
id: 525
title: Hades cannot be installed or played on the tablet itself, and its page does not say so
status: resolved
symptom: on the Android tablet a Windows game's page offers only "Play on fedora"; there is no Install and no word that the tablet cannot hold the game
state_items: [S052, S077]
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

Done on 2026-12-24:
- Wine runs in openSU's own process on the tablet: `winecfg` shows on its Windows desktop there. Android's rules for
  current apps needed two changes in the Wine fork (547cf34391c).
- Controllers reach a game: one plugged in after Hades' menu is up moves its menu.
- A paired device's game says where it is installed ("Installed on fedora").
- Its page has **Install here** where this device could install the game once signed in to Steam; it opens the sign-in.
  "Use this PC's Steam login" is gone from devices with no Steam client.

Shown the same evening on the MatePad, with the user's sign-in by QR: Install on Hades' page, its saves from Steam's
cloud, Play to the game's menu, and Quit back to openSU. What that first start showed wrong is 527 and 528.
