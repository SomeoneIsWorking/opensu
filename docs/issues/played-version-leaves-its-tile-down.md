---
id: 674
title: Playing one version of a game leaves its tile low in Recently played
status: resolved
symptom: On the Ally Toy Story 2 was just played as its Revamped port, and its tile is not near the top of a list sorted by recently played
state_items: []
tags: [library, versions, sort]
created: 2026-12-31
updated: 2026-12-31
---

# Playing one version of a game leaves its tile low in Recently played

Reported 2026-12-31 on the Ally.

## Cause

`library::order` (`src/library/game.cpp`) sorts single versions by their own `lastPlayed`, and a tile stands where the version it shows stands.
The tile shows the disc, as a port with a title of its own comes after the game itself, so the time of the port never counts.
"Continue playing" already takes the latest of all versions.

## Fix

`library::lastPlayedOf` (`src/library/titles.cpp`) is the one rule for when a game was last played: the latest over its versions. `order`,
"Continue playing" and the tile's "Last played" line use it. Test: `library_query`. Not seen on the Ally yet.
