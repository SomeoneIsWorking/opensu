---
id: 570
title: Dust sometimes crashes when it is the first game started after openSU opens, on the Mac's arm64 Wine
status: open
symptom: Dust An Elysian Tail (Windows) ends in System.IndexOutOfRangeException in FNA's LzxDecoder.Decompress while loading; the screen stays black and openSU shows it running
state_items: []
tags: [macos, wine, fex]
created: 2026-12-26
updated: 2026-12-26
---

# Dust sometimes crashes on its first start, on the Mac

Reported 2026-12-26 by the Mac's session, on the player's M2 Mac: openSU ada3816f6, fumarole 0b8e98b, Wine
`wine-arm64-df571d4-fex-829c048`.

- 3 of 15 starts through openSU crashed, all three the first game start after openSU opened (3 of 5 such
  starts, 0 of 10 later ones). Started by fumarole alone on the same Wine and prefix: 0 of 16, 10 of them with
  the processor kept busy.
- The exception comes from `Dust.Game1.LoadInitContent`, unpacking a content file. The files verify clean.
- Cause unknown. openSU starts other work of its own at the same moment (library, art, network), and
  FEX's memory ordering with several threads is a suspect; neither is shown. The Wine session has the logs.

The black screen that stays is Wine's debugger holding the crashed program: the Mac's Wine does not set
`ShowCrashDialog` to 0 in `wine.inf`, as the other builds do (540). That is the Mac Wine's to change.
