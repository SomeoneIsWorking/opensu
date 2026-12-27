---
id: 595
title: Search does not find an added game by the program that runs it
status: open
symptom: Search for "Country-Box" on the PC or the Ally lists no games
created: 2026-12-27
updated: 2026-12-27
---

# Search does not find an added game by the program that runs it

Reported by the player 2026-12-27: searching for Country-Box finds nothing, on the PC or on the Ally.

On the PC, `own-games.json` holds both games Country-Box runs, under their own titles: "Donkey Kong Country Returns HD"
and "Donkey Kong Country: Tropical Freeze". Neither title has "Country-Box" in it.

Cause: `src/library/library_query.cpp:searchShelf` matches a game's title alone, never the file or the program an added
game starts. Read from the code and the library file; not reproduced in the product. What the Ally's library holds was
not checked.

Next: with the player's go, an added game also matches by its program's file name, ranked after title matches.
