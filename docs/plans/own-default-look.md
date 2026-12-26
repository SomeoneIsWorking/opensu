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

## Backlit

Two folders, `backlit` (dark, the default, since the dark Showcase is what was liked most) and
`backlit-light`. What `theme.json` cannot say yet and gets:

- `home.style`: the interface style the theme starts in, here Showcase, until the player picks one. A
  player who picked a theme or a style by hand keeps both through the update.
- `gameColours: "full"`: every ground, surface, ink and line of the theme takes the hue of the chosen
  game's art and keeps its own lightness and contrast, so menus and Settings are in its colour too, not
  only the accent and a faint wash. With no art, or that setting off, the theme's own hue stands: openSU's
  violet, never grey.
- `home.lightArt`: Showcase in a light theme gets light shades and dark words. Today it is dark in
  every theme.

Built 2026-12-26 as designed. Decided on the way, from its pictures with real covers:

- One hue at a time. The art's second colour is left out of a full tint: a blue game's focus bar running into
  red was a colour too many.
- Showcase's chosen section is a filled pill, as drawn, and the focused one takes the menus' focus fill, in every
  theme. A dark theme's washes show under Showcase too, so the ground runs through as in the menus.
- On light art a logo's pale parts are made dark where they stand straight on the ground (`shadedForLight`), and the
  clock gets a pill of the ground's colour, since the art behind it may be any colour.
- Split and Wall write on the theme's accent in its `onAccent` instead of always white.
- `"iisu"` was saved as the style whether or not it was picked, so it reads as not picked: an install that never
  chose a theme or a style starts in Backlit and Showcase, and anything else chosen stays. The style is now called
  Tiles (`"tiles"`), and the themes iiSU and iiSU Dark are called Glass and Glass Dark.

Marquee, Cartridge and Field were built the same day, each light and dark: Marquee and Field in Showcase (square
covers under a slanted edge; large covers without art over map contours), Cartridge in Tiles. They keep their own
colours rather than the game's, since the colours are what each is.

The user does not like Cartridge or its dark counterpart (2026-12-26), so both were taken out of what ships the
same day. Whoever had one chosen gets Backlit, as for any theme that is gone, and keeps the other settings. The
labelled tiles (`tiles.style: "label"`) stay in the format for downloaded themes.

Left: the README's pictures and the trailer, with the next release.

At phone size (2728x1264, 3 px per dp) all three were looked at on 2026-12-26: Cartridge starts from two rows, so
its tiles stay large there, and a 1280x800 screen still lays out three.
