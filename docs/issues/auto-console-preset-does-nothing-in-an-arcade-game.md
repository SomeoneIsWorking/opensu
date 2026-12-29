---
id: 626
title: The automatic console visual preset changes nothing in an arcade game
status: investigating
symptom: In Alien vs. Predator (arcade) picking the visual preset that follows the console leaves the picture as it was
state_items: []
tags: [libretro, shaders, arcade]
created: 2026-12-29
updated: 2026-12-29
---

# The automatic console visual preset changes nothing in an arcade game

Reported 2026-12-29 on the Ally: with Alien vs. Predator (arcade) running, the visual preset that picks the look of the
game's console was chosen, and the picture stayed the same.

Wanted (2026-12-29): when the look needs something that is not there, openSU offers to download it.

## Cause

`assets/visual-presets.json` gives only the NES and the PlayStation a look, so `VisualPresets::forConsole` finds none for any
other console and `layeredVideo` leaves the picture as None, without a word. The shader pack is not on the Ally either; a
preset that names a shader falls back to its filter, again without a word.
