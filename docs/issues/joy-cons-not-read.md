---
id: 351
title: Joy-Cons connected over Bluetooth are not read as controllers
status: fixed
symptom: on the Ally, Joy-Cons that hid-nintendo has set up (nodes for each half) do nothing in openSU
state_items: S003
tags: [input]
created: 2026-12-18
---

# Joy-Cons connected over Bluetooth are not read as controllers

Reported 2026-12-18 (Ally): the player's knockoff Joy-Cons do not work in openSU.

Observed: both halves connected and set up by hid-nintendo (`Joy-Con(L)` event28, `Joy-Con(R)`
event27, each with an IMU node), yet neither opensu-pads nor the shell logs them at all, so
`EvdevDevice::openPad` turned them down before either counted them as a controller. Expected:
each Joy-Con works as a pad.

Cause: `gamepad/pad_translator` `PadCapabilities::isGamepad` takes a device as a pad only with
BTN_SOUTH and ABS_X/ABS_Y. hid-nintendo gives each half one of them: the right Joy-Con has the face
buttons but its stick as ABS_RX/ABS_RY (capabilities `abs=18`), the left one the stick but its
buttons as the d-pad (`abs=3`, no BTN_SOUTH). Single Joy-Cons were never supported, original or
knockoff.

Two shapes are possible, and which one is the player's call: the two halves joined into one pad
(what joycond does on other distros), or each half on its own, held sideways, as a small pad.

Fix: Joy-Con halves are known by their ids and read through `gamepad/joycon_layout`, joined by
default ([plan 352](../plans/joy-cons.md)).

Seen on the Ally after the fix (2026-12-18): the pair joins, but the knockoff left half's stick
reads off centre. hid-nintendo uses the user calibration stored in the pad ("using user cal for
left stick"), and with it the stick rests at Y 16406 of ±32767 and X never goes positive, so left
did not register in openSU. The stick's own calibration is wrong, not openSU's mapping; the player
calibrates it in openSU, whose per-axis rest and ends absorb the offset.
