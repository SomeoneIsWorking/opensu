---
id: 349
title: Each press on a Pro Controller served by opensu-pads reaches openSU twice
status: investigating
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
