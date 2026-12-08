---
id: 219
title: Astro Bot gets no gyro and swapped face buttons when launched from Painted Wall
status: open
created: 2026-12-05
updated: 2026-12-05
---

# Astro Bot gets no gyro and swapped face buttons when launched from Painted Wall

Reported by the player on 2026-12-05 (Fedora, Z01 controller in DS4 mode), relayed by the
`astrobot` session: Astro Bot (own:10) gets no gyro, and square and triangle are swapped, when
launched from Painted Wall. Launched from a terminal (`astrobot_probe play`), both work.

Evidence from the `astrobot` session: AstroHybrid's input relay logs "first motion sample" when it
reads the real pad's motion sensors. It appears in a terminal launch
(`astrobot-linux/env-assets/play-logs/20261204-135346`) and in none of three own:10 launches from
Painted Wall (20261204-141916, 20261204-142028, 20261205-002510). Painted Wall's journal shows
`steamPads=virtual`: the launch gives the game only the virtual pads, which carry no motion sensors.

Expected: a game launched from Painted Wall sees the player's motion sensors and its face buttons
by position, as it does from a terminal.

Priority, the user's words on 2026-12-05: gyro support had been asked for many
times. Gyro passthrough comes first.

## Cause

- Buttons: `gamepad/pad_translator.cpp` read every pad's face buttons by xpad's codes (X is
  BTN_X/BTN_NORTH). Sony's drivers report Square as BTN_WEST and Triangle as BTN_NORTH, so a
  DualShock 4's Square became Y. Fixed by `PadCapabilities::positionalFaces` (bc56a691).
- Gyro: the only virtual pad was a uinput Xbox 360 pad, and uinput cannot set the `uniq` SDL pairs
  a pad's motion node by. A held pad with a motion node now drives a virtual DualShock 4 made
  through uhid (`gamepad/virtual_pad`, `dualshock4_report`, `uhid_device`), fed the pad's motion
  (dfbd0eb3, b9e861d1). Its calibration makes the kernel's own units, its version (0x0111) is the
  one SDL's database maps by position, and its id is one no connected real pad has, which the
  launch's `SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT` lists.

## Checked

- `virtual_dualshock4` test: hid-playstation binds it; buttons, sticks, gyro and accel come back
  from its pad and motion nodes in the kernel's units.
- An SDL2 probe under the launch's allow-list reads it as "PS4 Controller" with gyro at the sent
  90 degrees a second and Square as the west button, through HIDAPI and through evdev.
- Painted Wall on Fedora (2026-12-05): a fake DualSense with motion, then a probe launched as a game, reads one "PS4 Controller" with the gyro sent and Square pressed after launch as the west button.
- Not yet: a launch of own:10 with the real pad (the `astrobot` session's play log).
- Ally (Bazzite), 2026-12-05: a fake DualSense with motion gets an Xbox 360 pad, with no motion.
  `/dev/uhid` is root-only there and a pad's motion node has no `uaccess`, so the shell can
  neither read the motion nor make the DualShock 4. Gyro there needs a udev rule giving both
  `uaccess` (`KERNEL=="uhid"` and `ENV{ID_INPUT_ACCELEROMETER}=="1"`), installed as root.
