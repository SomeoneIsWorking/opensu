---
id: 337
title: The Ally's gyro in games
status: done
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

## Driver built (2026-12-17)

opensu-os plan 25's `asus-ally-pad` gives the pad "ASUS ROG Ally Gamepad" and its motion node
"ASUS ROG Ally Gamepad Motion Sensors" (`INPUT_PROP_ACCELEROMETER`, the pad's unique id, the
bmi323 read at 200 Hz, SDL's x, y, z as the chip's x, -z, y). Loaded as test modules on the Ally:

- The motion node reports 200 times a second with the Ally's own unique id on both nodes. At rest
  in its dock the accelerometer reads about 0.3 g along y and 0.97 g along -z.
- SDL 3.4.22 lists the pad with gyro and accelerometer, and plays its rumble.
- TotK's bundled SDL (3.4.18) lists it with gyro and accelerometer too, run as root. As the seat's
  user it saw only the openSU pad, because the pad service took the pad's `uaccess` and the motion
  node has none. Now the service leaves the Ally's pad alone, and opensu-os gives the motion node
  `uaccess`.

Still to show once the kernel is in the image: SDL as the seat's user, then TotK's camera.

## Remote play (2026-12-17)

A guest's pad motion now reaches the host's game. The guest says in its play request that its
first pad has motion sensors (`"motion": true`) and sends that pad's motion each frame it changes
(`PacketKind::PadMotion`). The host gives that guest a DualShock 4 seat instead of the Xbox pad,
so SDL on the host sees gyro and accelerometer, and the turn stops whenever the guest's menu takes
the controls or the stream ends. A lent seat (the host player's own) and a kept pad (Isolated
Steam) stay as they were, without motion. Older openSUs on either side keep working, without
motion. Still to prove on the devices: the Ally as guest, Fedora hosting TotK.

## On the image (2026-12-17)

Image 4701ff3c booted on the Ally: TotK's bundled SDL, run as the seat's user, lists "ASUS ROG Ally
Gamepad" with gyro and accelerometer, and no openSU pad. Still to show: TotK's camera turning, and
remote play's motion from the Ally to a game hosted on Fedora.

## Shown in TotK (2026-12-17)

The player confirmed the Ally's gyro in TotK on the Ally itself (openSU 0.7.2-254, after a4d6ced96
let a held game see the pad left whole), and over remote play from the Ally to TotK hosted on
Fedora (openSU 0.7.2-252, the guest's pad a virtual DualShock 4 there). The remote test ran while
two lint runs held Fedora at a load of 36, and the player saw inputs lag. To retest on a quiet
Fedora before calling the lag a bug.

## Through openSU's pad (2026-12-17)

The player: with the pad left whole, games read the Ally's raw pad, so they kept getting input while
the Guide menu was open and never saw the calibration. Games should read openSU's pad, gyro and
all, the same way. opensu-pads serves the Ally's pad again: its service pad is an Xbox pad with a
motion node beside it, both carrying the service pad's phys as their unique id, which SDL pairs.
uinput cannot set a unique id upstream (it went in once and was reverted), so opensu-os's kernel
carries `UI_SET_UNIQ` (SomeoneIsWorking/linux 595bbc0b3, kernel `7.3.8-ogc4.1.opensu3`). The motion
node follows the pad's claim: at rest under the menus its gyro is held still, so a turn in progress
stops. a4d6ced96's pass for the pad left whole is gone; the service pad's id is already allowed.
Other pads with motion keep their DualShock 4.

Where it stands (2026-12-17 evening):

- Kernel: UI_SET_UNIQ committed and pushed to the fork (SomeoneIsWorking/linux `595bbc0b3`), pinned in
  opensu-os (`5dab2ad`, kernel `7.3.8-ogc4.1.opensu3`). The kernel image build was still compiling on
  Fedora when the session ended (log `~/agents/opensu-os/kernel-build.log`).
- opensu-os: the udev rule moving motion-node `uaccess` to `openSU pad Motion Sensors` is uncommitted
  in `~/repo/opensu-os`. The Ally sleep-blocker rule change is committed (`4d3aac0`).
- openSU: the code is in the working tree of `~/repo/opensu`, uncommitted. It builds clean, and the
  new `virtual_pad_motion` test passes on this kernel. `retro_runner` fails with "No available video
  device" (environment, unrelated). Lint fails only on clang-format violations in the new code
  (`pad_handover.cpp` 72-73, `virtual_pad.cpp` 499-513, `virtual_pad.hpp` 5-8 and 94).
- To do: format, commit both repos, build the kernel and the image, install on the Ally, and show in
  the product on the Ally: games read openSU pad with gyro, no input while the Guide menu is open,
  calibration applied. `calibrationKey` is `name + " " + uniq`, keyed on the physical pad, so the
  stored calibration for the Ally pad still applies once it is served again; the raw axis ranges read
  from the driver: X -2816..32767, Y -513..32767, RX 2816..32767, RY -1..32767, Z/RZ 0..255.
