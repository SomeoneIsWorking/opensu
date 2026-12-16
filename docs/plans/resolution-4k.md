---
id: 320
title: A 4K choice in a game's Resolution row
status: in-progress
created: 2026-12-16
updated: 2026-12-16
---

# A 4K choice in a game's Resolution row

From the player's agenda, relayed by the coordinator (2026-12-16, Fedora): the Resolution row of a
game's settings should offer 4K. On HEAD it offers only the screen's own size and shares below it
(5/6, 3/4, 2/3, 1/2).

Design:

- `scaling.resolution` gains `4k`: the game sees a screen 2160 pixels tall, as wide as the
  screen's shape makes it (3456 x 2160 on a 1280 x 800 screen, 3840 x 2160 on a 16:9 one), and
  Gamescope shrinks it to the screen with the row's filter. It is listed first, named by the size
  it comes to, and left out on a screen 2160 or more pixels tall, where it would be no larger.
- The size follows the same path as the shares (`settings::ScalingSettings::renderSize`, applied
  at the next launch through `app::GamePresentation`).
