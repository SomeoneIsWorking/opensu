---
id: 425
title: In the Channels theme a finger's prompts cover the start of the clock
status: resolved
symptom: After a touch, Search, Flat and Layout at the bottom left stand over the first digits of the time
state_items: [S070]
tags: [interface-themes, touch]
created: 2026-12-23
updated: 2026-12-23
---

# In the Channels theme a finger's prompts cover the start of the clock

Seen 2026-12-23 in a frame of Home at 1280 x 800, 1.5 pixels per dp, after a tap.

Cause: `src/ui/hud.cpp:Hud::clockBesideDock` asked only whether the window is 600 dp wide. That is enough
beside a pad's prompts, which stand in a column, but a finger's stand side by side and reach the time.

Fix: with a finger's prompts the time and date stay beside the dock only where the prompts' panels leave them
room, else they take their line over the prompts, as on a narrow window.

Seen 2026-12-23 in a frame of the Ally's Home at 1280 x 800, 1.5 pixels per dp, after a tap: the time and date
stand on their own line over the dock, clear of Search, Flat and Layout. At 1920 x 1080, 2 pixels per dp, they
stay beside the dock with room to spare.
