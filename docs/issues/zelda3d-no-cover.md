---
id: 261
title: Zelda3D: Revamped has no cover
status: fixed
created: 2026-12-08
updated: 2026-12-08
---

# Zelda3D: Revamped has no cover

The player, 2026-12-08 (MacBook Air), with a screenshot of Library's search "zelda" on the Mac,
Zelda3D: Revamped on fedora drawn as a grey tile with a "Z": "Zelda not showing icon here, idk if it
has one, ask its agent for one".

The shortcut (`z3d.desktop` on Fedora) names `Icon=z3d`, a placeholder drawing (three coloured
blocks on navy, `~/.local/share/icons/hicolor/scalable/apps/z3d.svg`), and no cover art.

Expected: the game's tile shows art of its own, like the other games beside it.

Asked the zelda3d-revamp agent for a cover and an icon, 2026-12-08.

The zelda3d-revamp agent added `X-PaintedWall-BoxArt=3ds/Legend of Zelda, The - Ocarina of Time 3D
(USA) (En,Fr,Es)` and an icon of its own (z3d-mods 4757389). The tile stayed a placeholder: the key's
system was looked up by its key alone (`n3ds`), so `3ds` named none and the fetch recorded a miss
without a word. `artwork_fetcher.cpp:ArtworkFetcher::fetchBoxPick` now takes any name a ROM folder
of the system takes (`roms::systemForFolder`: `3ds`, `n3ds`, `nintendo3ds`) and logs a name that
matches none. The miss the old lookup left in Fedora's cache was removed once. Shown on Fedora
2026-12-08 in a hidden run on the player's profile: Zelda3D: Revamped shows Ocarina of Time 3D's box.
