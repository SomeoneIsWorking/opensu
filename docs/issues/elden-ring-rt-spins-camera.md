---
id: 379
title: R2 spins the camera in Elden Ring on the virtual DualShock 4
status: resolved
created: 2026-12-20
---

# R2 spins the camera in Elden Ring on the virtual DualShock 4

Reported 2026-12-20 from the Ally, streaming Elden Ring from the Fedora host: pressing RT sets
the camera spinning. It followed 377's fix, which gave the virtual DualShock 4's report its
controls.

## Cause

With R2 held, the pad's raw report (R2 255) and XInput (RT 255, right stick at rest) were both
right, so the spin comes through the pad's other face: Proton read it over hidraw, which also
shows it as a DirectInput Sony device, and a generic DirectInput mapping puts its Rx and Ry
(the triggers) on the right stick. Before 377 that device had no axes, so nothing leaked.

## Fix

Since 2026-12-29 a game gets an Xbox pad unless it is set to see a PlayStation one ([611](../plans/gyro-with-xbox-glyphs.md)),
and the variable names that Xbox pad.

`gamepad::EvdevPads::hold` gives a game `PROTON_DISABLE_HIDRAW` for the virtual DualShock 4's
id, so Proton reads it through SDL as an XInput pad only.

The variable alone did not reach Wine's device service: `winedevice.exe` is started by the
prefix's shared session (`launch::SharedSessions::join`), which ran with the display's and the
session's environment but not the game's, so it still opened the pad's hidraw node.
The launch now adds the pads' environment to the game's `SharedSession` (`ShellApp`), so the session starts with it; the rest of the game's environment (its sound sink, control file) stays the game's.

Proven 2026-12-20 on build 0.7.2-380: the device service carries `PROTON_DISABLE_HIDRAW` (its hidraw
handle is now SDL's DualShock 4 driver), and the player confirmed RT attacks without turning the
camera in Elden Ring, streamed to the Ally.
