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

## Next

Pair the controller from the host side so the bond is stored, then check the input node and
openSU reading it.
