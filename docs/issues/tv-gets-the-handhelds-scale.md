---
id: 554
title: On the TV, openSU is drawn at the handheld's scale
status: resolved
symptom: everything in openSU is far too large on a TV; the log says "glass 160x100 mm, built in" while the TV is shown
state_items: []
tags: [display, dock, ally, session]
created: 2026-12-25
updated: 2026-12-25
---

# On the TV, openSU is drawn at the handheld's scale

Found 2026-12-25 in the docked Ally's log: every start on the 58-inch TV at 1920x1080 reads "glass 160x100 mm, built in" and
"2 pixels per dp", which is right for the Ally's own 7-inch panel. A 1080p TV is meant to get 1.25, so everything was
drawn 60 % larger than designed.

## Cause

- `display::connectedPanel` took the glass of a built-in screen before any other, though the session's Gamescope shows
  on the TV. `shownScreen`, which the sound follows, chose the other way round.
- The TV states a monitor's glass (800 x 450 mm) in its EDID's timing and its real 127 x 72 cm beside it. Believing the
  timing, it would have been read as a desk monitor, at 1.
- The scale was kept while the size in pixels stayed, so docking or undocking between two 1920x1080 screens kept the
  first one's.

## Fix

`shownScreen` is the one answer to which screen is shown, its glass included: the enabled one, an external one first. A
size in centimetres that is clearly larger than the timing's is believed. When `ScreenSound` finds another screen shown,
the scale is decided again. `recommended_scale_test` covers it on made-up connectors with this TV's EDID.

Shown on the Ally, docked to that TV (0.7.2-926-g18f45030, 2026-12-25): the start before it logged "glass 160x100 mm,
built in" and "2 pixels per dp", the first one of this build "glass 1270x720 mm" and "1.25 pixels per dp".
