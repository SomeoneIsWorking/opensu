---
id: 605
title: One entry per theme, with a dark mode switch for those that have one
status: done
created: 2026-12-29
---

# One entry per theme, with a dark mode switch for those that have one

Asked 2026-12-29: a theme is listed once. A dark mode switch chooses between its light and dark sides, and a theme may have
only one side. This replaces the separate light and dark themes of `dark-themes.md` (301).

- A theme's folder holds both sides; what they share is written once.
- The switch stands under Interface theme and is absent, or says so, for a theme with one side.
- A player's saved choice of a former dark theme becomes that theme with dark mode on.
- The catalogue (566) lists a theme once in the same way.

## Built 2026-12-29

- `theme.json` takes a `light` and a `dark` object, both or neither, which set colours alone over the shared part
  (`docs/design/interface-themes.md`, Light and dark). Backlit, Marquee, Field, Glass and Channels are one folder each, their
  colours as they were.
- Settings › Appearance › Dark mode, under Interface theme, absent for a theme with a single look; one choice for every theme.
- A settings file or `--theme` with a former id gets its theme on that side (`InterfaceThemes::choiceOf`).
- A theme's script is told the side (`d.dark`), so one with colours of its own can follow it.
- `opensu --check-theme` measures and draws both sides; an index lists the folder, so a theme once.
