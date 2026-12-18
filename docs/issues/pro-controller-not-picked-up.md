---
id: 348
title: A Pro Controller connected to the Ally is not picked up as a controller
status: investigating
symptom: a Pro Controller paired over Bluetooth on the Ally connects at the Bluetooth level but never shows up as a controller in openSU
state_items: S003
tags: [input, bluetooth]
created: 2026-12-18
updated: 2026-12-18
---

# A Pro Controller connected to the Ally is not picked up as a controller

Reported 2026-12-18 (ROG Ally): a Pro Controller connected on the Ally is not picked up as a
controller in openSU.

Expected: the controller shows in Devices › Controllers and drives the shell and games.

## Findings (2026-12-18, Ally)

- BlueZ 5.88 goes through the connect at the Bluetooth level (`Connected: yes`, ACL up) but
  rejects the HID profile: `profiles/input/device.c:hidp_add_connection() Rejected connection
  from !bonded device /org/bluez/hci0/dev_98_B6_E9_FF_12_8C`.
- No HID device is created and the kernel makes no input node for the controller: only the Ally
  pad and `openSU pad` nodes exist in `/dev/input`. openSU scans evdev nodes, so there is nothing
  for it to read, and its log never names the controller.
- `/var/lib/bluetooth/CC:5E:F8:5E:2E:8E/98:B6:E9:FF:12:8C/info` has `Trusted=true` and no
  `[LinkKey]`; `Bonded` is false and after the link drops `Paired` is false too, so the pairing
  never stored a bond.

## Findings (2026-12-18 later, Ally, reported again as not working)

- The bond is stored now: `bluetoothctl info` shows Paired, Bonded and Trusted yes.
- The controller connected at 14:40 and 14:43 local time. The HID device came up (hid-generic made
  an input node for a moment, and openSU logged a nameless controller connecting and going), then
  hid-nintendo took it and its probe timed out: `Failed to get joycon info; ret=-110`, `Failed to
  initialize controller`, `probe with driver nintendo failed with error -110`. The controller did
  not answer the driver's first subcommand over Bluetooth, so no input node is left.
- Nothing else had the device open: no Steam, joycond, InputPlumber or HHD runs, and openSU opens
  hidraw only for Wii remotes (057e:0306, 0330) and DolphinBars, never 057e:2009.
- The Ally's Bluetooth is the MediaTek MT7922; `bluetooth.disable_ertm` is Y. The kernel is
  openSU OS's 7.3.8, whose hid-nintendo carries no patch.

## Next

Pair the controller from the host side so the bond is stored, then check the input node and
openSU reading it.
