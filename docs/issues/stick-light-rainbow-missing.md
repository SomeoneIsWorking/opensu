---
id: 266
title: Rainbow is missing from Stick lights on the Ally
status: resolved
created: 2026-12-08
updated: 2026-12-23
---

# Rainbow is missing from Stick lights on the Ally

The player, 2026-12-08 (device not stated; the Ally, the only handheld with stick lights): Rainbow is missing from the stick lights, which the player took as work undermined since it had existed.

Expected: Devices › Controllers › Stick lights offers Rainbow, as it has since 87a3ab8c
(2026-11-25).

## Cause

No commit removed it. Bazzite 45.20261205 (2026-12-05) brought a new Ally LED driver: its
`ally:rgb:joystick_rings` now takes full colour (`multi_max_intensity` 16777215, was 255) and its
files are writable without root. `device::RingLights::colours()` now reads true, so colours go to the
files directly, and `app/ring_light_settings.cpp:RingLightSettings::rainbow` offered Rainbow only on
the helper's path (`throughHelper() && installed()`), which a colour-carrying driver never takes.
The helper's rainbow is the controller's own hidraw command and does not need the LED files.

## Fix

Rainbow is offered on an Ally's lights (`RingLights::rogAlly`) whenever this openSU's helper
is in place, whatever the files carry; a colour still goes to the files when they take it. A
missing or older helper on such a driver has a row that installs it for the rainbow.

## Shown on the Ally (2026-12-23)

The player's settings on the Ally hold `ringLightColour: Rainbow`, picked on the row this fix put
back.
