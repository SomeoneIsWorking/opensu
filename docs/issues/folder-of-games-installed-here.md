---
id: 639
title: No folder can hold just the games installed on this device
status: investigating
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

Asked for 2026-12-29 on the Mac, as the wider design: things such as "installed here" are filters, and whatever can be filtered by can
also fill a folder. The user didn't know the shelf has filters at all. It has: Select, or Tab on a keyboard, opens them
(`src/app/shelf_options.cpp`: "Installed games only", the source, hidden games). So filters need to be easy to find, one list of filters
should serve both the shelf and the folders, and "Installed games only" has to say or settle whether a game streamed from another device counts.

Written with plan 640, not built: New automatic folder takes any filters, "Where: Installed on this device" among them, which holds every
game with a version installed on this device, ROMs included, and none that only streams. The shelf's "Installed games only" is that same
filter now. Games can still be put in or taken out by hand.
