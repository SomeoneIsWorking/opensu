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
- 2026-12-30: resolution (`app::ScreenResolution`, `Settings::screenModes`), in openSU's own session: Settings › Display
  has the shown screen's modes with their rates (`host::modesOf`, from the DRM card), and one picked is taken back after 15
  seconds without an answer. The Gamescope fork gives a real output another mode on `GAMESCOPE_OUTPUT_MODE`, or its own
  for 0 x 0. The Ally's dock offers its TV 3840 x 2160 at 30 Hz and less only, which is why Gamescope picks 1920 x 1080 at 60.
- Left: seen on the Ally with its TV.
