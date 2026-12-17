---
id: 337
title: The Ally's gyro in games
status: in-progress
created: 2026-12-17
---

# The Ally's gyro in games

The player, 2026-12-17 (relayed by the Fedora coordinator): the Ally's gyro should work in games,
starting with the TotK port, which reads gamepad motion through SDL (`motion = 1` by default, with
calibration in its totk.ini).

Today the IMU is `iio:device0` (bmi323-imu, anglvel and accel). Games see "Microsoft X-Box 360
pad" (xpad) and "openSU pad", and neither has a motion node. HHD and InputPlumber are not running.

## Design question

Two owners are possible:
- openSU's pad service adds a motion node to the openSU pad, fed from the bmi323 (an evdev node
  with `INPUT_PROP_ACCELEROMETER`, which SDL pairs with its pad).
- The Ally driver of opensu-os plan 25 presents the motion as part of the one device.

The first is quick but is userspace glue of the kind the player wants gone. The second is the kernel
path, but it bridges two kernel drivers (HID and the bmi323 IIO driver).

Proof: SDL reports gyro and accelerometer on the pad on the Ally. Then in TotK, tilting the Ally
turns the camera or aims the bow.

## Decision (2026-12-17)

The player chose glue first and the driver later. openSU's pad service adds the motion node now, as
an approved stopgap marked `STOPGAP` in the code. It is removed once opensu-os plan 25's driver
carries the motion.
