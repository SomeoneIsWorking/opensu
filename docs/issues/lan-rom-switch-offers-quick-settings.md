---
id: 208
title: A ROMs-on-<device> switch offers Add to Quick settings
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# A ROMs-on-<device> switch offers Add to Quick settings

Reported 2026-12-03 (ROG Ally), about Settings › LAN › ROMs on fedora › Arcade (Whole console and
each game's switch): "And this doesn't need a "Add to quick settings""

## Observed

The hints on those switches show "Add to Quick settings".

## Expected

Rows that pick which of a paired device's ROMs come here are not offered for Quick settings.

## Fix (2026-12-03)

`SettingsRow::pinnable`, which `QuickLayoutEditor::pinnable` honours; `LanRoms::subPage` turns it
off for every row of a ROMs-on page and its consoles. Seen on Fedora: ROMs on bazzite's Ask again
shows only Select, where it showed Add to Quick settings before.
