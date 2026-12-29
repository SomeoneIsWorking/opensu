---
id: 637
title: A game shows another game's art when SteamGridDB does not have its title
status: investigating
symptom: Toy Story 2 on the PC shows with the cover, wide picture and logo of Disney Pixar's Brave
state_items: []
tags: [artwork, steamgriddb]
created: 2026-12-29
updated: 2026-12-29
---

Reported 2026-12-29 on the Mac: the PlayStation Toy Story 2 of the PC has everything of Brave. The user suspects the two were matched
by the words Disney and Pixar alone.

Wanted: a game that shares only its maker's name is no match, and a game without art shows none rather than another game's.

The dump's name is "Disney-Pixar Toy Story 2 - Buzz Lightyear to the Rescue! (USA)". `SteamGridDb::lookUp` searches SteamGridDB for
that title and takes the first answer, whatever it is called.
