---
id: 349
title: Each press on a Pro Controller served by opensu-pads reaches openSU twice
status: resolved
symptom: on the Ally, every button press on the Clutch (a Switch Pro clone read through opensu-pads) acts twice in openSU's menus
state_items: S003
tags: [input]
created: 2026-12-18
---

# Each press on a Pro Controller served by opensu-pads reaches openSU twice

Reported 2026-12-18 (Ally), once the Clutch worked under the patched hid-nintendo (issue 348): its
button presses arrive in openSU twice.

Observed: one press acts twice. Expected: once.

Lead: when the pad connected, openSU logged two controllers, `Pro Controller` (the real pad, lent
by opensu-pads) and `openSU pad DualShock 4` (opensu-pads' virtual pad for it). The shell is meant
to skip a service pad and read the real one only (`EvdevPads::add`, `VirtualPad::servedNode`).

Cause: `gamepad/evdev_device` `EvdevDevice` took a node's phys from `EVIOCGPHYS` alone.
hid-playstation leaves the input nodes of opensu-pads' DualShock 4 with no phys (seen on the Ally:
`phys=` on the node, `HID_PHYS=opensu/pads/event29` on its HID device), so `EvdevPads::add` did not
know it as a service pad and the shell read it beside the real pad it was lent: each press came
from both.

Fix: a node with no phys takes its HID device's `HID_PHYS`. Covered by `virtual_dualshock4_test`
("its node is read as the service pad of the pad it stands for"), which fails without it. The udev
check that keeps service pads from the seat (`EvdevDevice::servedAt`, run by the image's
opensu-pads) reads the same phys, so it reaches the Ally with the next image.
