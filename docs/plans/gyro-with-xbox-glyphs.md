---
id: 611
title: Gyro in a game that still shows Xbox buttons
status: in-progress
created: 2026-12-29
---

# Gyro in a game that still shows Xbox buttons

Asked for on 2026-12-29: with gyro on, the game is given a DualShock 4 and so draws PlayStation buttons. The player wants
gyro and Xbox buttons together.

## What openSU does today

- Ally, a game run there: an Xbox pad with a motion node beside it, paired by a unique id that only opensu-os's kernel lets
  uinput set ([337](ally-gyro-in-games.md)). SDL games get both already.
- Any other Linux, a pad with motion sensors: a DualShock 4 through uhid, for every game, whether it reads motion or not.
- A game streamed from such a host to a pad with motion: the same DualShock 4.
- Gyro as mouse needs none of this: openSU turns the motion into mouse movement itself.

## To find out

1. Whether an Xbox pad and its motion node can be made through uhid on an ordinary kernel, so SDL pairs them. That would
   give every SDL game both, with nothing to choose.
2. Windows games: on Windows no Xbox pad has motion, so a game that reads motion looks for a PlayStation or Switch pad by
   its id. Most games read none, and for those an Xbox pad loses nothing.

## Found (2026-12-29)

A small program made the pads through uhid on Fedora's ordinary kernel (7.3.11) and read them with SDL 3.4.22:

- An Xbox Series pad under its Bluetooth id (045e:0b13) is bound by the kernel's `hid-microsoft`, which also gives it rumble.
- A second uhid device with the same unique id, one motion collection, bound by `hid-generic`, is its motion node. Its
  gyro range has to be declared so the kernel works out 1024 counts per degree a second (±1833 degrees for ±32767).
- SDL lists one pad of type `xboxone` with accelerometer and gyro. 1 g reads as 9.81 m/s², 10 degrees a second as
  0.1745 rad/s, a button arrives, and a rumble comes back as output report 3.

Not tried: a game, SDL2, and a Windows game under Proton.

Reported the same day: I Am Fish shows PlayStation buttons on the Ally although it has no gyro support. The game's own log
names its controller: `Xbox` in the runs on the Ally (12-26, 12-29), `Playstation` in the ones streamed there from the PC
(12-27, 12-29). A guest whose pad has motion gets a DualShock 4 on the host, whatever the game (`EvdevPads::motionPad`).

The rule asked for: a PlayStation pad only for a game known to need it, or by the player's choice for that game. Anything
else is an Xbox pad, and nothing is asked.

## Design

- A real pad with motion becomes an Xbox pad with a motion node beside it, for games run here, for a streamed guest and for
  opensu-pads' service pads: uinput's where the kernel sets a unique id (the Ally), else the Bluetooth pad found above
  (`VirtualPad`, `XboxReport`). Games that read motion through SDL get gyro and Xbox buttons; Windows games get an Xbox pad.
  Gyro as mouse goes on working, since openSU does it.
- A Windows game that reads a PlayStation pad's motion itself cannot have both: the same id tells it the motion's format and
  which buttons to draw. Its settings have Controllers › Controller the game sees: Xbox (default) or PlayStation. Nothing
  is asked.
- An emulator bound to its pad by GUID and button number gets the wired Xbox pad its bindings name. Until now a pad with
  motion was a DualShock 4 there too, which such an emulator was not bound to.

## Built (2026-12-29)

All of the design. The tests make the pads on Fedora's kernel: every button, stick, the motion node's gyro and
accelerometer, a rumble, the ids, and a game set to PlayStation beside a service pad that is an Xbox one.

A small Windows program under GE-Proton 11-12 on Fedora: the new pad is an Xbox controller to it (XInput slot 1, raw device
045e:0b13), every button and the right trigger arrive and its rumble comes back. Set to PlayStation, it sees Sony's pad raw
(054c:05c4) beside XInput, with buttons and rumble. For that Proton has to read the raw device, so `PROTON_DISABLE_HIDRAW`,
which [379](../issues/elden-ring-rt-spins-camera.md) added for the DualShock 4 every game got, is now for the Xbox pad only.

## Still to do

- Eden and the other bound emulators: gyro on an ordinary kernel, by writing the wireless pad's GUID and numbers too.
- To be seen by the player: a game streamed from Fedora to the Ally showing Xbox buttons, and gyro in one that has it.
