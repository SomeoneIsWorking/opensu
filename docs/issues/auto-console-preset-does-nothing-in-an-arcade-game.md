---
id: 626
title: The automatic console visual preset changes nothing in an arcade game
status: resolved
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

## Fix

- The catalog gives every console a built-in core plays a look: `television` (crt-lottes, the core's own aspect, no frame) for
  arcade and the consoles that played on a television, `handheld` (`handheld/zfast-lcd.slangp`) for the handhelds. NES and
  PlayStation keep their frames. Of the pack's LCD shaders, `lcd-grid-v2` halved the brightness, `lcd3x` tinted every pixel
  and `sameboy-lcd` drew stray lines at 1080p on Kirby & the Amazing Mirror; `zfast-lcd` did none of that.
- `VisualPresets::gapsOf` says whether a look lacks its shader or its frame, and `LookParts` asks before `EmulatorDownloads`
  fetches either: when the look is chosen and, once per part, at the launch of a game that keeps it. Frames no longer download
  unasked. The running game takes the look as the download ends (`LayeredSettings::artChanged`), one still starting with its
  first picture.
- The Video page says which part is missing and what stands in.

Looked at in a hidden openSU with Alien vs. Predator on MAME 2010 and no shader pack: asked at the choice, Not now, the game
started without a second question and showed the CRT filter; asked again as the look was chosen over the game, Download, and
crt-lottes was on the running game as the 11 s download ended (`/look/answer`, `/state`'s `lookQuestion`). FinalBurn Neo, the
Ally itself and the handheld cores other than mGBA were not looked at.
