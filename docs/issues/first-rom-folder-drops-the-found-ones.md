---
id: 439
title: Adding a ROM folder by hand drops the folders openSU had found
status: resolved
symptom: The library falls from 96 games to 5 after one ROM is added
state_items: []
tags: [library, roms]
created: 2026-12-23
updated: 2026-12-23
---

# Adding a ROM folder by hand drops the folders openSU had found

Found 2026-12-23 in a hidden run on Fedora, proving [Add to openSU](../plans/add-to-opensu-from-desktop.md); not reported by
the player.

Cause: with no folder set, openSU uses the ones it finds; the first one set by hand replaced them all
(`src/app/shell_app.cpp:addRomFolder`).

Fix: `src/app/rom_folder_settings.cpp:keepRomFolder` first keeps the folders in use, then adds the new one. Shown in the
same run after the fix: 97 games with the added one. Test `theFirstRomFolderKeepsThoseFound`.
