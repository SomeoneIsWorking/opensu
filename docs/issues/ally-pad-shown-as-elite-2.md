---
id: 276
title: The Ally's own pad is named as an Xbox One Elite 2 pad
status: resolved
created: 2026-12-10
updated: 2026-12-10
---

# The Ally's own pad is named as an Xbox One Elite 2 pad

The player, 2026-12-10 (Fedora, about the Ally): it is the Ally's own pad, shown wrongly as an Xbox One
Elite 2. The calibration log of their recalibration at 14:13 is named
`Microsoft-X-Box-One-Elite-2-pad-20261210-141313.csv` (issue 267), and openSU names the pad the same
way elsewhere.

Expected: the Ally's built-in controls are named as the Ally's pad.

## Cause

`host/input_plumber.cpp` (`readableTargets`) turns InputPlumber's Steam-only target for the Ally's
controls into an Xbox Elite pad so openSU and games can read it. InputPlumber makes that a uinput
device named "Microsoft X-Box One Elite 2 pad", and `gamepad/evdev_device.cpp` took every pad's
name from the device (`EVIOCGNAME`). InputPlumber's own name for the device is "ASUS ROG Ally"; the
firmware's product family is "ROG Ally".

## Fix

`EvdevDevice::shownName`: a virtual node (under `/sys/devices/virtual`) named as InputPlumber's
Elite pad takes the machine's `device::family` ("ROG Ally"); a real Elite pad, on USB or Bluetooth,
keeps its own name. `PadInfo::name` is the shown name and `PadInfo::calibration` the calibration's
key, still from the device's own name, so the calibration saved at 14:13 still applies.
Checked with `handheld_test` (the family from a fake `/sys/class/dmi/id`); the Ally's InputPlumber
pad is virtual (`/sys/devices/virtual/input/input27`) and its `product_family` is "ROG Ally".
Shows from the next start of openSU on the Ally.
