---
id: 429
title: Volume keys show no volume display and leave the Audio page's slider still on the Ally
status: investigating
symptom: on the Ally, pressing the volume keys shows no volume bar, and the slider in Settings > Audio does not move
state_items: []
tags: [overlay, volume, ally, settings, guide]
created: 2026-12-23
updated: 2026-12-23
---

# Volume keys show no volume display and leave the Audio page's slider still

Reported 2026-12-23 on the Ally (openSU's session, 0.7.2-406): the volume keys bring up no volume
bar. With Settings > Audio open, the keys do not move its volume slider either.

## Reproduced

2026-12-23 on the Ally with Settings > Audio open from the Guide menu: `wpctl` took the volume from
40% to 45% and back. `/state` followed `volumePercent` both ways, `volumeShown` stayed false and
`framesDrawn` did not move, so openSU learned of the change and drew nothing.

## Cause

- `app/shell_app.hpp`, the `show` hook of `volume_`: it shows nothing while the Guide menu or Quick
  settings is open, taking a Volume row there for the display. The Guide menu has no Volume row any
  more, and it counts as open under a page opened from it.
- `app/settings_controller.cpp` `SettingsController::refresh`: the pages' rows are built once and
  kept until something calls `refresh`; nothing does when the volume changes, on the Audio page or
  in Quick settings. Plan 383 is the general answer to that.
