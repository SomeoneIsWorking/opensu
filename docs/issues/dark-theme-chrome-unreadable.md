---
id: 412
title: Parts of the top and bottom bars cannot be read in the dark themes
status: open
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
