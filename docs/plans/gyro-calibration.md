---
id: 354
title: Gyro calibration
status: planned
state_items: S003
created: 2026-12-18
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
