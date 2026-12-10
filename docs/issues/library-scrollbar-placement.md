---
id: 240
title: The game list's scrollbar sits by the buttons, away from the games
status: resolved
created: 2026-12-06
updated: 2026-12-06
---

# The game list's scrollbar sits by the buttons, away from the games

Status: fixed 2026-12-06: Flow's bar is centred in a row gap under the last row
(`ui::HomeLayout::scrollTrack`), seen on Fedora at 1920x1080 about 12 px under the games instead of 57.

The player, 2026-12-06 (Fedora desktop): the game list's scroll bar should be closer to the games and
further from the buttons below.

## Expected

The scrollbar runs beside the games it scrolls, with clear space between it and the prompts below.
