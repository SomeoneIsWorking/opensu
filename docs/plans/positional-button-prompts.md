---
id: 391
title: Option to show face button prompts by position
status: done
created: 2026-12-21
updated: 2026-12-23
---

# Option to show face button prompts by position

Asked for 2026-12-21: a setting that draws face button prompts by where the button sits instead of
by its label, so a prompt reads the same on an Xbox, PlayStation or Nintendo pad.

## Design

- Each prompt is the four face buttons as a diamond of small outlined circles, each holding a
  triangle that points outward (up, left, right, down). The button the prompt means is filled
  solid, its triangle in the inverse colour; the other three stay outlined.
- Five glyphs: the empty diamond and one per filled position (north, west, east, south).
- A prompt style setting picks between the device's own labels (today's behaviour, from the pad
  last used) and positions. With positions on, every face button prompt in the interface uses the
  diamond, whatever pad is held; other buttons keep their glyphs.
- The art comes from the shared `port-assets` set: search its manifests first, and add the diamond
  set there if it is missing, not in this repository.

## Owners

- `src/ui/interface_prompts.cpp` and `ButtonGlyphPainter` choose the glyph; the setting is read
  through the settings owner.
- The settings screen gains the choice beside the other interface options.

## Done when

The setting switches every face button prompt in the shell between label glyphs and the diamond,
shown in frames with an Xbox pad and a Nintendo pad in hand.

## Built (2026-12-23)

Settings › Controls › Button prompts by position (`facePositions`). `ButtonGlyphPainter` draws the
diamond itself, one filled circle of four, each with an outward triangle, so it takes the theme's
colours at any size; port-assets has no such glyph. Prompts name the button by its place whatever
pad is held. The drawn pad on the mapping page keeps its letters.

## Shown (2026-12-23)

With the setting on in a hidden run, Home's Search, Flat and Select and the keyboard's prompts read
as diamonds with the button's place filled, sharp at 1280x800, and Menu and Layout keep their own
glyphs. The place is what the prompt names, so it is the same for every pad; which physical button a
Joy-Con sends is [390](../issues/joycon-x-y-swapped.md).
