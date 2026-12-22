---
id: 429
title: Volume keys show no volume display and leave the Audio page's slider still on the Ally
status: resolved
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

## Fix

The volume is an observable value (`audio::SystemVolume::observed`, plan 383's first phase). The
display shows every change but one the player makes on a Volume or Mute row, which shows it itself
(`VolumeControl::setPercent`, `toggleMute`); no menu hides it. Settings follows the value
(`SettingsController::follow`), and Quick settings with it, since it draws Settings' rows.

## Shown

2026-12-23 on the Ally, a hidden openSU of this build on a copy of the player's settings, with the
volume keys sent to its window: frames show the display over the home screen, the Guide menu, the
Audio page and Quick settings, the Audio page's slider going from 50 to 60 and Quick settings' from
60 to 45 with the keys. The Ally's own buttons in its session follow once the build runs there.
