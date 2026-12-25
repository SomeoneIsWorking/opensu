---
id: 560
title: A swipe between Channels' pages can stay on the page or go back one
status: resolved
symptom: swiping left or right in Channels sometimes settles on the same page and sometimes turns to the page before
state_items: [S048, S070]
tags: [touch, home, channels]
created: 2026-12-25
updated: 2026-12-25
---

# A swipe between Channels' pages can stay on the page or go back one

Reported 2026-12-25: a swipe to the side in Channels behaves oddly: at times the page does not turn, at
times it goes one back.

Cause: `src/ui/home_grid.cpp:HomeGrid::drag` added the finger's travel to `dragShift_`, which after a turn
still held that turn's whole slide (nearly a page the other way; only `pageShift` fades it with time). The
next swipe the same way therefore came out short, or as one to the other side.

Fix: a drag starts from where the page stands, and the finger's own travel and speed decide the turn. A
finger thrown back at the end leaves the page. `home_screen_flow_test` swipes there and back with a pause,
during the slide and without one; it failed before the fix.
