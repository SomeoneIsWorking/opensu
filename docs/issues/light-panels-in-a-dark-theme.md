---
id: 446
title: The mapping card, the chord list and the volume display stay white in a dark theme
status: resolved
symptom: opening Controller mapping in Channels Dark puts a white card over the dark page
state_items: []
tags: [ui, theme]
created: 2026-12-23
updated: 2026-12-23
---

# The mapping card, the chord list and the volume display stay white in a dark theme

Found 2026-12-23 (Fedora, Channels Dark) in a frame of Settings › Controls › Global chords: the card is white with
violet glyphs while everything else is dark in the theme's blue.

## Cause

`ui/mapping_page_painter.cpp`, `ui/chord_hint_painter.cpp` and `ui/volume_osd_painter.cpp` drew in the fixed light
`ui::palette` of `ui/paint.hpp`, from before there were themes, and no one handed them the theme's.

## Fix

The three draw in `ui::PanelInks`, made from the theme's palette, which `Shell::recolour` hands them as it does the
keyboard. The fixed palette is gone.

## Shown (2026-12-23)

A hidden run in Channels Dark: the Global chords card and its picker are dark, with the theme's blue
on the glyphs and the chosen tile. The chord list and the volume display draw from the same inks.
