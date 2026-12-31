---
id: 675
title: A ROM's page has no More and does not say where its file is
status: resolved
symptom: On the Ally Toy Story Racer's page has no More and no location of the ROM
state_items: []
tags: [details, roms]
created: 2026-12-31
updated: 2026-12-31
---

# A ROM's page has no More and does not say where its file is

Reported 2026-12-31 on the Ally, as two defects of one page.

## Cause and fix

`ui::detailsOf` left More out where nothing could be installed or removed ([616](installed-versions-hidden-under-more.md)), which is every ROM of
one version. Hide game is in More now, above what removes, so every game has a More. The fact "File" was the player's own games' alone; every
game with a file of its own has it. Test: `game_details`. Not seen on the Ally yet.

On Android a ROM in a picked folder shows its document address, which is hard to read.
