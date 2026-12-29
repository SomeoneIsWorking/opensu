---
id: 639
title: No folder can hold just the games installed on this device
status: open
symptom: the player wants a folder of installed games that leaves out the ones other devices stream, and finds no way to make it
state_items: []
tags: [ui, folders, lan]
created: 2026-12-29
updated: 2026-12-29
---

# No folder can hold just the games installed on this device

Asked for 2026-12-29 on the Mac: a folder that shows only installed games, so it passes over the ones that would be streamed from another
device. A folder can fill itself only by a rule for Steam's favourites or for a store tag (`src/library/player_folders.hpp`), and none holds
the games installed here. It should keep itself up to date as games are installed and removed, and be easy to find when making a folder.
