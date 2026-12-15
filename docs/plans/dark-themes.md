---
id: 301
title: Dark interface themes as themes of their own
status: planned
created: 2026-12-15
---

# Dark interface themes as themes of their own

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
