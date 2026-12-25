---
id: 558
title: A default look of openSU's own
status: in-progress
created: 2026-12-25
---

# A default look of openSU's own

Asked 2026-12-25: the default theme should move away from the look made to resemble iiSU (the glass
tiles on a dotted ground, theme `glass`). openSU has not followed iiSU for a while.

From here on iiSU settles nothing about how openSU looks or works: "iiSU does it so" is not a reason in
a design, a comment or a test, and a comment or a number that says only that goes when its code is
touched. Credits, the reference documents and reading iiSU's own theme packs stay.

## What is known to be liked

Showcase's drawing and the designs posted with it; not liked: grey, bland menus, green Add buttons, and
blurred copies filling the gaps round a picture (408, 294).

## Steps

1. Drawings of a few different looks on the same Home, menu and Settings screens, light and dark, for
   the user to choose from. Shown 2026-12-25; the user likes all four and left the choice open, so
   Backlit becomes the default and the other three join the theme list (pictures and their maker in
   `env-assets/looks-2026-12-25`, out of git for the covers in them):
   - Marquee: cream or aubergine, red accent; the chosen game's art above a slanted edge, square covers below.
   - Cartridge: yellow or cobalt; tiles like labelled cartridges on a flat bright ground.
   - Backlit: the whole screen takes its colours from the chosen game; upright covers under its art.
   - Field: sage or forest green with map contours, orange accent; large upright covers, no art behind.
2. The chosen one built as an interface theme and made the default, with the style (iiSU's, Wall,
   Showcase) it starts in. The present look stays in the list; whoever chose it by hand keeps it.
   All four are folders of their own, which 566 lets carry a script.
3. The style called iiSU gets a name of its own, and the README's pictures and the trailer show the new
   default.
