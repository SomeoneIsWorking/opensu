---
id: 220
title: Hold a button to aim with the gyro as a mouse
status: done
created: 2026-12-05
---

# Hold a button to aim with the gyro as a mouse

Asked for 2026-12-05 (ROG Ally): whether M1 (the Ally's back button) can be mapped so that, while held, the gyro acts as a mouse for gyro aim.

Same message, on why the Z01 shows games a DualShock 4 rather than a generic pad with gyro: "why
don't we just present them as an SDL controller with gyro, does that work or not?" A game sees
devices through the system (evdev and hidraw on Linux, HID through Wine), never another process's
SDL pad, and the Xbox 360 protocol has no motion; a pad that carries gyro to every game has to be a
real motion pad's protocol, of which the DualShock 4 is the most widely read.

## What exists

- Mappings can bind the back buttons (L4, R4, L5, R5; the Ally's M1 is R4) to pad buttons, chords
  and keyboard keys (mapping-keyboard-outputs.md).
- Motion reaches games only through the virtual DualShock 4. Nothing turns motion into mouse
  motion.

## To build

- A mapping output "Gyro as mouse while held": while the bound button (M1 by default on the Ally)
  is held, the pad's gyro moves the pointer through the stage's mouse (libei, as remote play's
  pointer does), yaw to horizontal and pitch to vertical.
- Bound from the mapping editor like other outputs, per game, per emulator and for every game.
- A sensitivity setting beside it.

## Status

Built 2026-12-17. A button's picker has a Mouse tab with Gyro as mouse while held
(`input::GyroMouse`, kept in `mappings.json` as `{"gyroMouse": {"speed": 150}}`), per game, per
emulator and for every game, and the card shows Gyro mouse speed (25% to 400%; 100% is 10 mouse
counts a degree) beside the buttons while one aims. The button sends the game nothing.

How it moves the mouse:
- The pad reader adds up each pad's gyro report by report over the reports' own timestamps
  (`gamepad::TurnTally`, `PadSource::takeTurns`), so the turn does not depend on the shell's frame
  rate. The Ally's motion node (asus-ally-pad, plan 337) reports at 200 Hz with timestamps, axes as
  SDL's: x pitch, y yaw.
- The shell follows the aiming buttons in the raw pad events, before its own controls take them
  (`input::GyroPointer`), so M1 is seen while the game has the pad. While one is held and the game
  has the controls, the turn moves the mouse: yaw to the left moves it left, the top tilted toward
  the player moves it up, at the button's speed, parts of a count kept while it is held.
- The motion goes to the game's Gamescope as relative pointer motion through its input emulation
  (`app::GameMouse`, libei client `gamescope-picture-pointer`), as remote play's pointer does, so a game's
  pointer lock keeps it.
- A pad without a gyro moves nothing, and the card says so when no controller connected has one.
- `/mapping/pick` picks a tile by its label (`button.r4 > Mouse > Gyro as mouse while held`).

In a host's game streamed here the motion goes to the host with the guest's pointer
(`RemoteMouse`, issue 389), beside the pad's motion for a DualShock 4 seat.

Not covered: chords (a gyro mouse is a held button's output).
