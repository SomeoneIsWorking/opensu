---
id: 412
title: Parts of the top and bottom bars cannot be read in the dark themes
status: resolved
symptom: under Channels Dark the store icons in the top bar are dark on dark, and a bright line crosses the button hints
state_items: []
tags: [ui, theme]
created: 2026-12-22
updated: 2026-12-22
---

# Parts of the bars cannot be read in the dark themes

Seen on Fedora, 2026-12-22 (`0.7.2-516`, Channels Dark), Home and the GOG folder:

- the top bar's Steam, Epic, GOG and downloads icons are dark on the dark bar, only their green dots show;
- the clock bar's rim is a near-white line across the whole screen, through the first of the button hints;
- the LB and RB caps beside the dock are almost invisible.

In both light and dark: a PC game's tile has an empty blue tab in its corner, where a console game
has its console's icon (`TilePainter::paintFrame`, the console being empty).

## Cause and fix

- `LauncherBadgePainter` drew the icons, their hover and the progress track in a fixed dark ink; they take
  the theme's `chromeInk` now, as the clock beside them does (`GlassLook`), and the dots' rim is dark on
  dark glass.
- `Hud::drawClockBar` drew its rim in white and its shadow in the ink, which is light in a dark theme:
  on a dark ground the rim is a faint line and the shadow black.
- `DockPainter` drew the LB and RB caps in a fixed gray; they take `chromeInk` too.
- `TilePainter::paintFrame` drew the corner tab before knowing whether there was a glyph for it; without one
  there is no tab. A store's game has its store's mark at the lower right.

## Left to show

Not built or seen yet: Home and the GOG folder in Channels Dark first, then iiSU Dark, Channels and iiSU,
with a pad, so the LB and RB caps show, and one badge with a download's progress.

Fixed 2026-12-22 (7d5af9f14): the badges, LB and RB and their hovers take the glass's ink
(`GlassLook`), the clock bar's rim follows the ground's light, and a platform frame has a tab only when
it has a glyph for it. Seen in Channels Dark on Fedora.
