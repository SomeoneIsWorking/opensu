---
id: 561
title: Channels' page arrows stand under the phone's camera and too near the edge
status: resolved
symptom: on a phone held sideways, the page arrow at the left edge sits under the camera hole
state_items: [S048, S070]
tags: [touch, home, channels, android]
created: 2026-12-25
updated: 2026-12-25
---

# Channels' left page arrow is drawn under the phone's camera

Reported 2026-12-25, and with it that the right arrow stands too close to its edge.

Cause: `src/ui/home_layout.cpp:arrowRect` measured from the canvas's edges, while the page beside it is
laid out in the safe area (`HomeLayoutInput::leftInset`, `rightInset`).
Its sizes were pixels as well (at most 64 wide and 26 from the edge), so on a phone's dense screen the
arrows were small and close to the edge.

Fix: the arrows stand in the safe area, sized and set off from the edge in dp (`home_layout_test`).
