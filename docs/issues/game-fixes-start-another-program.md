---
id: 632
title: A game whose store entry starts a launcher shows the launcher instead of the game
status: open
symptom: Resident Evil 5 on the Mac fills openSU's window with its launcher's black console
state_items: [S067]
tags: [wine, launch, mac, game-fixes]
created: 2026-12-29
updated: 2026-12-29
---

# A game whose store entry starts a launcher shows the launcher instead of the game

Reported 2026-12-29 on the Mac: Resident Evil 5 (Steam 21690) shows only its `Launcher.exe`'s console, `res = 1, err = 0x00000057,
Invalid parameter.`, while `re5dx9.exe` runs and draws unseen. The user doubts Windows shows that console, and wants a compatibility
list for games like this one, Borderlands 2 among them.

What exists: `assets/game-fixes.json` (GE-Proton's fixes) has a `replace` field naming the program to start instead, Borderlands 2's
`Launcher.exe` -> `Borderlands2.exe` among some twenty. `game_fixes.cpp` reads it and only logs that openSU does not do it. Resident
Evil 5 has no entry.

Wanted: the swap is applied to every launch, and openSU's own entries sit beside GE-Proton's without being lost when those are renewed.

Apart from the list: openSU laid out the console and not the game's window, though the game reports one. The cause is open.
