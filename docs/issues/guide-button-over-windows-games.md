---
id: 546
title: Swiping in from the left shows no Guide button over a Windows game
status: investigating
symptom: on the phone the swipe from the left edge no longer brings the Guide button
state_items: []
tags: [android, wine, touch]
created: 2026-12-25
updated: 2026-12-25
---

Reported on the phone (HONOR 600) on 2026-12-25 while Zuma's Revenge was running.

The shell's edge button (`src/ui/edge_guide_chrome.*`) shows over games the shell draws or sees
touches for. A Windows game has its own activity, which gives every touch to Wine and leaves the
edge to Android's Back gesture.

Fix: `EdgeButtons` takes touches that start at the edge of a Windows game, keeps Android's Back gesture off
its middle, and shows the menu button where the shell has it, with a keyboard button under it.

Seen on the MatePad on 2026-12-25 with an injected swipe over Zuma's Revenge: both buttons show, and the keyboard button opens
the keyboard. A finger's swipe is still to be tried.

The same on the phone on 2026-12-25 (0.7.2-935). Since plan 556 the buttons are the shell's own (`ui::EdgeGuideChrome`), seen on the phone on 2026-12-26 with an injected swipe.
