---
id: 654
title: Interface size and resolution kept for each screen
status: in-progress
created: 2026-12-30
updated: 2026-12-30
---

# Interface size and resolution kept for each screen

Asked 2026-12-30 (Ally on a TV): the TV and the built-in display each need an interface size and a resolution of
their own. Today one size (`Settings::uiScale`) goes for both, so what suits the handheld is wrong on the TV.

## Design

- Interface size and the screen's resolution are kept by the screen shown (`display::DrmScreen::identity`, as
  `Settings::screenSinks` keeps its sound). A screen without its own size takes the one set so far.
- Settings › Devices › Display names the screen its rows are for. Moving to the other screen applies that screen's
  values at once.
- In openSU's own session the resolution is the output mode Gamescope drives the screen in; on a desktop the desktop
  keeps it. A game's own Resolution setting stays a share of the screen's.

## Progress

- 2026-12-30: interface size (`Settings::screenUiScales`, `app::interfaceSize`), kept for the screen it is set on and
  taken as soon as another screen shows.
- Left: the resolution. The TV offers 3840x2160 and Gamescope picks 1920x1080; it has no request for another mode of a
  real output, so the Gamescope fork gets one, and the stage follows the output's size.
