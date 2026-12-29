---
id: 301
title: Dark interface themes as themes of their own
status: done
created: 2026-12-15
---

# Dark interface themes as themes of their own

Replaced 2026-12-29 by one entry per theme with a dark mode switch (`theme-dark-mode.md`, 605).

Asked 2026-12-15 (Fedora PC): dark mode for openSU. The user then narrowed it: rather than making
every interface theme support a dark mode, add separate dark themes.

## Design

- No light/dark switch and no dark variant inside a theme's format: a dark theme is another folder
  under `assets/interface-themes/` (beside `glass` and `channels`), picked in the same theme
  setting.
- Start with dark counterparts of the bundled themes (`glass-dark`, `channels-dark`), using only
  the tokens the theme format already has; a token the dark look cannot express is added to the
  format for every theme, not special-cased.
- Shown as screenshots of Home, a game's details and Settings in each dark theme.

## Progress

- 2026-12-16: `glass-dark` (iiSU Dark: dark violet-grey palette, the dotted ground, iiSU's tiles)
  and `channels-dark` (Channels Dark: Channels' pages and channel tiles on a slate ground, its
  font, cues and loop copied into the folder) ship, using only existing tokens. The top bar's glass
  pills, breadcrumbs, status pill and touch buttons drew iiSU's light glass and ink whatever the
  theme; they now take the dark glass by the ground's luminance and the theme's `chromeInk`
  (`ui::glassLook`), so Glass keeps its look and Channels' chrome ink reaches the breadcrumbs.
  Shown in a hidden openSU: Home, Aurora Quest's details and Settings › Appearance in each.
