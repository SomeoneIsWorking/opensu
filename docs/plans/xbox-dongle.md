---
id: 297
title: Xbox wireless dongle from openSU (pairing and disconnecting controllers)
status: planned
created: 2026-12-15
---

# Xbox wireless dongle from openSU

Asked 2026-12-15 (Fedora PC): full Xbox wireless dongle support. On the PC that means the user's
own xone fork (`SomeoneIsWorking/xone`, already installed, with software pairing through the
dongle's `pair` sysfs attribute). From openSU's interface the player starts pairing and
disconnects a controller, without the desktop shortcut or a terminal.

## Design

- The driver fork owns the dongle: pairing on/off (`pair`), and a per-controller disconnect
  (power off one client) added to the fork beside it.
- openSU's Devices screen lists the dongle and its controllers, with Start pairing (showing the
  pairing state until a controller joins or it times out) and Disconnect per controller.
- Access to the attributes goes through the fork's udev rule, not root at run time.
- The dongle going dead after sleep is [298](../issues/xbox-dongle-dead-after-sleep.md).
