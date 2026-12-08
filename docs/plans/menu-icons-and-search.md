---
id: 166
title: Icons on menu items, and a search over the menus
status: in-progress
created: 2026-12-02
---

# Icons on menu items, and a search over the menus

Asked 2026-12-02 (ROG Ally), from [menus-too-complex](../issues/menus-too-complex.md): "My only
proposal is adding icons to items. And also menu search probs."

## Status

Icons built 2026-12-03: Settings' category tabs, the Guide's rows and the details page's rows
(`SettingsRow::icon`, drawn by `ui::addRow` on a screen that has icons). Settings' own rows have
none yet. Search built 2026-12-03: the search card lists the Settings categories and rows the
text names after the games, and A on one opens Settings there (`SettingsController::find`). Rows on
Settings' deeper pages and the Guide's are not searched.

Asked 2026-12-03 (ROG Ally): a search in Settings, perhaps one in Game
settings too, or the main search finding Game settings items

## To build

- Menu items (Settings categories and rows, Guide, details page rows) carry icons.
- A search that finds any setting or menu item by name and opens it there.
- A search inside Settings, and either one inside Game settings or the main search finding Game
  settings' rows (to decide and report).
