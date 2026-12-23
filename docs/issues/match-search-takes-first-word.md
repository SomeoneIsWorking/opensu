---
id: 401
title: Matching a game to one Steam does not sell searches for its first word only
status: resolved
symptom: Schmidt could not be matched to Super Metroid, since the search turned into "Super"
created: 2026-12-22
updated: 2026-12-23
---

# Matching a game to one Steam does not sell searches for its first word only

Reported 2026-12-22 (Fedora): matching Schmidt, a Super Metroid port added from a folder, to "Super Metroid" searched
for "Super" and offered other games.

## Causes

1. `src/app/game_match_controller.cpp:GameMatchController::findSteamApps` drops the name's last words until Steam finds
   something. Steam has no "Super Metroid", so it searched "Super", showed that as the name and put its eight games ahead
   of any box art of the full name.
2. `src/artwork/libretro_index.hpp:boxArtSystems`, the systems whose box art an added game is offered, holds nothing
   older than the PlayStation, so Super Metroid's was never looked for.

## Fix

`GameMatchController::find` asks every source for the whole name before any is asked for it without its last word
(`library::matches::shorterNames`), and an added game is also offered box art of `artwork::olderBoxArtSystems`
(NES to DS), only where the player picks. Open until Schmidt has been matched to Super Metroid in the running openSU.

2026-12-23: a third cause: the libretro index page is no longer served for every console, so the names of box
art could not be read. They now come from the thumbnails repository's own tree when the listing is not there
(`src/artwork/libretro_index.*`).

2026-12-23: proven in a hidden run on Fedora: an added game called Schmidt, Match a different game, Search
another name with Super Metroid lists its SNES and Wii covers, and picking one gives the game that box art on
its page. A listing is asked of GitHub once per console and kept 30 days, since GitHub answers sixty requests
an hour.
