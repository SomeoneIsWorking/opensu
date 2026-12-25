---
id: 153
title: A swipe in from the left edge shows a button that opens the Guide
status: in-progress
created: 2026-12-02
updated: 2026-12-25
---

# A swipe in from the left edge shows a button that opens the Guide

Asked for 2026-12-02 (after the Ally's Guide button stopped answering; touch screens: the Ally, the
Android tablet): perhaps a swipe from a screen edge opens the Guide or shows its buttons; from the bottom is taken by Android, so from the right, or from the left where the Guide is: a swipe from the left reveals a button that opens the Guide.

Status: built 2026-12-02 (`input/edge_swipe.*`, `ui/edge_guide_chrome.*`; Gamescope fork 034abf35 and
cc0a1f28). Inside Gamescope the window takes the touches that start in the left edge band
(`GAMESCOPE_EDGE_TOUCH_LEFT`), is kept above the game in X's stacking, and takes input only in that
band while the game has it; on Android the band is kept off the Back gesture. Shown on the Ally
over Super Metroid with a uinput touchscreen: the swipe showed the button, the tap opened the Guide.
On the tablet (BKY-W09) an injected swipe (`adb shell input swipe`) showed the button on Home; a
finger's swipe against EMUI's Back gesture is still to be seen.

## To build

- A finger dragged in from the screen's left edge makes a Guide button visible at that edge, in the
  shell and over a running game.
- Tapping it opens the Guide menu, as the Guide button does.
- It goes away on its own when not tapped.
- The left edge, not the bottom (Android's own gesture) or the right.

## Proof

On the Ally's touch screen over a running game, and on the tablet: swipe in from the left, the
button shows; tap it, the Guide menu opens.

## Seen over a game (2026-12-23)

A hidden run on its stage: a finger dragged in from the left edge over Kirby & the Amazing Mirror
shows the button at that edge.

Left: a finger's swipe on the tablet, against EMUI's own Back gesture.

On the phone and the tablet an injected swipe brings the button over a Windows game (546, 2026-12-25).
