---
id: 379
title: R2 spins the camera in Elden Ring on the virtual DualShock 4
status: open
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

`gamepad::EvdevPads::hold` gives a game `PROTON_DISABLE_HIDRAW` for the virtual DualShock 4's
id, so Proton reads it through SDL as an XInput pad only.

The variable alone did not reach Wine's device service: `winedevice.exe` is started by the
prefix's shared session (`launch::SharedSessions::join`), which ran with the display's and the
session's environment but not the game's, so it still opened the pad's hidraw node.
`SharedSessions::join` now starts the session with the first game's environment too.
