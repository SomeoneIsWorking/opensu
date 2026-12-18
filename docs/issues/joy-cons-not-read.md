---
id: 351
title: Joy-Cons connected over Bluetooth are not read as controllers
status: investigating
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
