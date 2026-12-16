---
id: 297
title: Xbox wireless dongle from openSU (pairing and disconnecting controllers)
status: in-progress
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

## Progress

- 2026-12-15: built against the interface above. `device::findXboxDongles` reads the dongles from
  `/sys/bus/usb/devices` (a hidden run only `<data>/hidden-usb`); Devices › Controllers lists each as
  "Xbox wireless adapter" with Start or Stop pairing and its controllers' Disconnect, says
  "Paired <name>" or "Pairing ended: no controller joined" when pairing ends by itself, and shows a
  dongle with no xone driver bound, or suspended (xone keeps it awake, so suspended is the dead state
  of [298](../issues/xbox-dongle-dead-after-sleep.md)), as Not working with what to do. Shown in a
  hidden openSU on a fake sysfs tree: pairing started by pad A, by Enter and by a tap, stopped by
  each, a joining controller announced and listed, Disconnect by a tap and by `/screen/pick` wrote
  `power_off`. Left: the real dongle, once the fork's module is installed on the PC.
- 2026-12-16: the fork's module is installed on the PC (`xone_dongle` 0.5.8-45-gdc21c34, exposing
  `pairing`, `active_clients`, `poweroff`, and `power_off` on the gip side), but no Microsoft
  adapter is on the PC's USB bus or the Ally's, so the real dongle is still unproven. Left: the
  adapter plugged into the PC; then Start pairing shown on Devices, a controller joining (its pair
  button pressed during the 60 s), and Disconnect turning it off.
- 2026-12-16: an adapter that does not enumerate at all (its firmware hung across sleep,
  [298](../issues/xbox-dongle-dead-after-sleep.md)) is shown too. With xone loaded and no adapter,
  each USB port stuck connecting is listed as "Xbox wireless adapter", Not responding, and asks
  the player to replug it if it is the adapter. Checked by `xbox_dongles_test` and
  `devices_controller_test` on a fake sysfs.
  Shown 2026-12-16 on Fedora in an ordinary run (`64d568e91`), with the adapter hung on port 3-2
  (`usb3-port2` state `default`): Devices › Controllers listed "Xbox wireless adapter", Not
  responding, naming port 3-2. A hidden run cannot show it: it reads only a fake `hidden-usb`.
