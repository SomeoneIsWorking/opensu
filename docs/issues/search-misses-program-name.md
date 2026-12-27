---
id: 595
title: Search does not find an added game by the program that runs it
status: resolved
symptom: Search for "Country-Box" on the PC or the Ally lists no games
created: 2026-12-27
updated: 2026-12-27
---

# Search does not find an added game by the program that runs it

Reported by the player 2026-12-27: searching for Country-Box finds nothing, on the PC or on the Ally.

On the PC and the Ally, `own-games.json` holds both games Country-Box runs, under their own titles: "Donkey Kong Country Returns HD"
and "Donkey Kong Country: Tropical Freeze". Neither title has "Country-Box" in it.

Cause: `src/library/library_query.cpp:searchShelf` matches a game's title alone, never the file or the program an added
game starts. Read from the code and the library file; not reproduced in the product.

The player agreed on 2026-12-27 that search should match the program too, and asked that Play name it: "Play
(Country-Box)" where it says "Play (Linux)" now.

Done 2026-12-27: `own::programOf` names the program of an added game that runs in an AppImage, from its file
(`identify::programName`). `searchShelf` lists the games it runs after title matches, on any version of the game, and
`versionLabel` shows it. An AppImage started by a command is now marked as one (`own::gameOf`), so its label is no
longer plain "Linux". A program with the game's own name, or one that is no AppImage, keeps the platform.

Focused tests pass (`library_query`, `own_games`, `game_details`, `game_identify`). In a hidden run on
Fedora 2026-12-27, "country-box" finds both games, and Tropical Freeze's page calls that version "Country-Box".
A paired device's listing still says the platform it is given (`versionPlatform`).
