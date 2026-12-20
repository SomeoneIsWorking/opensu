---
id: 351
title: Joy-Cons connected over Bluetooth are not read as controllers
status: resolved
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

Seen on the Ally after the fix (2026-12-18): the pair joins, but the left stick turns only in the
bottom-left quarter of what openSU shows, and calibrating in openSU made it worse. The kernel
already reports it that way: the left half's node (`Joy-Con(L)`), turned through full circles,
gives X from -32767 to -120 and Y from 120 to 32767, a circle of half the range about
(-16400, 16400), clipped at 0. openSU passes a joined pair's sticks through unchanged, so the fault
is before openSU: hid-nintendo applies the calibration stored in this knockoff ("using user cal
for left stick") and that calibration, or its reading of it, puts the centre half a range off.
openSU's calibration not correcting a
stick with an off-centre rest is a second fault, not yet traced.

Cause (2026-12-18): both halves answer an SPI read that starts inside a calibration block with
0xFF (0x8012 and 0x6046 read 0xFF; 0x8010 and 0x603D give the data), and hid-nintendo read the
left half's user calibration from 0x8012 and the right half's factory one from 0x6046. All-0xFF
decodes to centre 4095, range 0 to 8190, which passes its check. Fixed in openSU OS's kernel fork
(707425c6: each calibration read from the start of its block, as a Switch reads it); with it
loaded on the Ally both sticks reach their whole travel and, calibrated in openSU, read round.
