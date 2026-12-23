---
id: 478
title: In the Showcase interface, a game's buttons are hard to reach with a controller
status: resolved
symptom: With a controller in the Showcase interface, Up from a game goes to the game above it, so the highlighted game's own buttons (Details among them) can only be reached from the first game of the list
state_items: []
tags: [ui, showcase, navigation]
created: 2026-12-23
updated: 2026-12-23
---

Reported 2026-12-23. The way to the highlighted game's buttons is Up, which the list of games takes first unless its
top game is highlighted. Told of a change that would stop at
the buttons on the way up, the player asked for the row of buttons to go and for A to open the details always.

Cause: `src/ui/showcase.cpp:Showcase::move` reached the buttons only from the first line, and A on a cover played
the game, so nothing else led to its details.

Fix: Showcase has no buttons; A, a click or a tap on a game opens its details, where Play is.

Shown 2026-12-23 in a hidden run on a copy of the player's library, 1280 x 800: Up from the second row goes to the
first, Up from there to the sections, and A opens the details with Play in focus.
