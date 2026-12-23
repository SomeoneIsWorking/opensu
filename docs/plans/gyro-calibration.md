---
id: 354
title: Gyro calibration
status: in-progress
state_items: S003
created: 2026-12-18
updated: 2026-12-23
---

# Gyro calibration

Asked 2026-12-18 (Ally): openSU has no gyro calibration. openSU calibrates sticks and triggers
(`gamepad/pad_calibration`) but a pad's motion sensors reach games and the gyro mouse as the
driver reports them.

## To build

- A gyro calibration beside the stick calibration, per pad: at least the gyro's resting drift
  measured with the pad held still and taken off every report, kept with the pad's calibration.
- It applies wherever openSU passes motion on: the virtual DualShock 4, the service pads, the
  gyro mouse and remote play's seats.

## Built (2026-12-23)

`gamepad::GyroRest` takes the mean of a still pad's gyro over the measurement and refuses one that
moved; `app::GyroCalibration` runs it from the pad's row in Devices › Controllers and keeps it with
the pad's calibration. The evdev source takes it off every report, so games, the gyro mouse and
remote play all get the corrected motion. `gyro_rest` covers it.

Left: a real pad whose view drifts, still after the calibration.
