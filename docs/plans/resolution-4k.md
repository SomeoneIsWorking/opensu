---
id: 320
title: A 4K choice in a game's Resolution row
status: done
created: 2026-12-16
updated: 2026-12-25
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

## Built (2026-12-16)

`settings::ScalingSettings::lines` holds the fixed height; `scaling4k` is the kept spelling.
Shown in a nested Gamescope at 1280 x 800: a game's Resolution list opens with "4K: 3456 x 2160"
above "Full: 1280 x 800" and the shares, the row and the section summary then read 3456 x 2160,
and launching the game logs `games see a 3456 x 2160 screen`, back to 1280 x 800 once it closed.
`game_presentation` checks the size and that a 2160-tall screen leaves the choice out.

2026-12-25: until now only the log said so. `resize` asked Gamescope for the size without allowing one past its output,
and Gamescope cut it to the screen's own: a small X11 program in a 1280 x 800 Gamescope saw a 1280 x 800 screen. With it
allowed the program sees 3456 x 2160 and its window fills that.
