---
id: 337
title: The Ally's gyro in games
status: planned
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

## Progress

- 2026-12-17, the approved stopgap does not work and is not landed (branch `plan-337-motion`):
  opensu-pads sampled the bmi323 through its IIO buffer (an `iio-trig-hrtimer` trigger at 200 Hz;
  the chip's x is the screen's right, its y points down the screen and its z into it, so SDL's x, y,
  z are the chip's x, -z, y, as HHD maps them; the firmware's mount matrix is wrong) into a uinput
  node with `INPUT_PROP_ACCELEROMETER`. On the Ally SDL showed the openSU pad without sensors: SDL
  pairs a sensor node with its pad by `EVIOCGUNIQ` (`SDL_sysjoystick.c:GetSensor`), and on a
  uinput device that ioctl fails with ENOENT, since uinput never sets a unique id (upstream's
  `UI_SET_UNIQ` was reverted). No uinput pad can carry motion SDL reads. The Ally was rolled back
  to the image it ran before.
- What can carry it, for the player to choose: the pad service's existing DualShock 4 (uhid and
  hid-playstation, which pairs pad and motion by address) for the Ally's pad, which changes what
  every game and emulator binding sees from the Xbox pad to a DualShock 4; a uinput unique-id patch
  in opensu-os's kernel, which upstream rejected; or opensu-os plan 25's driver directly.

## Decision (2026-12-17, later)

The stopgap cannot work (uinput sets no unique id, so SDL never pairs a motion node with the
openSU pad). The player chose the kernel driver: the Ally's motion comes from opensu-os plan 25's
one-device driver, with no fake DualShock and no uinput kernel patch. The pad-service code is
dropped. Its findings stay here for the driver: the chip's x, -z, y are SDL's x, y, z (as HHD maps
them), and the firmware's mount matrix is wrong.

## openSU pads with motion (2026-12-17)

The player wants every pad with motion, on Fedora and on the Ally, presented as an openSU pad
carrying its motion, not as a DualShock 4. Possible route, unproven: uhid's create call takes a
`uniq`, which uinput cannot set, so an openSU pad and its motion node made through uhid could share
the unique id SDL pairs on. Still to find: which kernel HID driver would give the motion node
`INPUT_PROP_ACCELEROMETER` (hid-generic may not), and whether the games' own SDL copies then pair
it. If this works, it replaces the DualShock 4 presentation on Fedora and covers the Ally until
plan 25's driver exists.

## Route settled (2026-12-17)

The player settled on one route: the Ally's kernel driver (opensu-os plan 25). The uhid openSU-pad
route is not pursued for the Ally, and the SDL device-sensor route is out (SDL has no Linux device
sensor backend).
