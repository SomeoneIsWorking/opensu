---
id: 166
title: Icons on menu items, and a search over the menus
status: done
created: 2026-12-02
updated: 2026-12-16
---

# Icons on menu items, and a search over the menus

Asked 2026-12-02 (ROG Ally), from [menus-too-complex](../issues/menus-too-complex.md): icons on the items, and probably a search of the menus

## Status

Icons built 2026-12-03: Settings' category tabs, the Guide's rows and the details page's rows
(`SettingsRow::icon`, drawn by `ui::addRow` on a screen that has icons). Settings' own rows have
none yet. Search built 2026-12-03: the search card lists the Settings categories and rows the
text names after the games, and A on one opens Settings there (`SettingsController::find`). Rows on
Settings' deeper pages and the Guide's are not searched.

Asked 2026-12-03 (ROG Ally): a search in Settings, and perhaps in game settings, or the main search finding game settings' items

## To build

- Menu items (Settings categories and rows, Guide, details page rows) carry icons.
- A search that finds any setting or menu item by name and opens it there.
- A search inside Settings, and either one inside Game settings or the main search finding Game
  settings' rows (to decide and report).

## Built 2026-12-16

- Icons on Settings' page rows, the rows that lead to more menus: Emulators and cores, BIOS files,
  Libretro, Consoles, Built-in cores, Global, Every game (streaming), Emulator mappings, Shortcuts,
  and LAN's ROMs and Profiles of each other openSU. Settings now draws a row's icon. Rows holding a
  value (switches, choices, sliders) stay without one, so an icon marks a way into a menu.
- The search reaches every Settings page a row opens (`SettingsController::find` walks them;
  game settings editors aside), naming the path ("Settings › Emulators › BIOS files"), and a
  result opens each page down to it with the row focused.
- A search inside Settings: Y (or Search) on any Settings screen opens the search card on Settings
  alone, leaving the shelf and its search as they are (`SearchScope`).
- Decided for Game settings: a search inside them rather than the main search finding them, since
  each game has its own and the main search cannot know which is meant. Y on a game's settings (or
  on Settings' Global, console and core editors, or Quick settings' Game tab pages) searches every
  setting of that editor and opens its page, and its group's, on it.

Shown in a nested Gamescope: Settings › Emulators shows the page rows' icons and Y Search in its
prompts; Y then BIOS listed BIOS files (Settings › Emulators) and No BIOS needed (Settings ›
Emulators › BIOS files), and A opened Emulators on BIOS files; on Gears Test's settings, Y then
"upscal" listed Upscaling (Gears Test › Resolution and upscaling) and A opened that page on it.
