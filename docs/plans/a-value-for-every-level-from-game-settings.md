---
id: 627
title: Game settings sets a value for the console, the core or every game, not only for the game
status: done
created: 2026-12-29
updated: 2026-12-29
---

# Game settings sets a value for the console, the core or every game, not only for the game

Reported 2026-12-29: from a game's settings a value can only be kept for that game. The levels under it are reachable through
"Defaults for other games" at the end of the first list, which is not where a value is chosen and was not found.

Said 2026-12-29: overrides in Game settings already worked the wanted way once and were lost along the way. They were:
`SettingSheet` (fbb3c4f2c, 2026-11-18; `git show dd74722ad^:src/app/setting_sheet.cpp`). dd74722ad (2026-12-23) put
`GameValueSheet`, which keeps a value for the game only, in its place.

What comes back, a setting's own sheet from Game settings:

- The value for all games first, then each override the setting has, least specific first (every libretro game, console,
  core, this game), each changed in place and removed by its × (X on a pad).
- Then Add override, a row for each level that has none; one just removed is offered back with its value.
- Where a more specific level decides, the row says which one and with what value.

Built 2026-12-29: `SettingSheet` opens from every setting's row again, in Game settings and on Quick settings' Game tab;
`GameValueSheet` and "Defaults for other games" are gone. A whole level is looked through and cleared in Settings › Game
settings and Settings › Runners › Emulators.
