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

## Driver interface (2026-12-15)

The fork's branch `maintained-rebase` gives openSU, as the signed-in user (its udev rule makes the attributes
writable), `pairing` (read 0/1; write 1 to start, 0 to stop; pairing ends after 60 s or when a controller pairs),
`active_clients` (slots in use) and `poweroff` (a slot, or -1 for all) on the dongle's interface, and on each
controller's adapter `gip<N>/power_off` (write 1). A controller's input device leads up to its `gip<N>`; the slot
index is not the `gip` number. Documented in the fork's README ("For programs"). Not yet installed on the PC (needs
root).
