---
id: 655
title: The TV switched to the machine's HDMI input and its volume changed from openSU
status: planned
created: 2026-12-30
updated: 2026-12-30
---

# The TV switches to the machine's HDMI input

Asked 2026-12-30 (Ally on a TV): openSU should be able to tell the TV to go to its HDMI input, and to change the TV's volume.

## What there is

- HDMI-CEC would be the direct way. The dock the Ally is on does not carry it: DPCD 0x3000 (CEC tunnelling) reads 0
  and the kernel, which has `DRM_DISPLAY_DP_AUX_CEC`, makes no `/dev/cec*`.
- The Android TV on the network announces `_androidtvremote2._tcp` (port 6466), the service phone remotes use. It needs
  no developer options: the TV shows a code once, typed on this side, and keeps the certificate.

## Design

- One owner for the TV (`src/tv/`), two ways to reach it: CEC where a `/dev/cec*` exists, else the Android TV remote
  service over TLS. Written from the public protocol descriptions; no copyleft code is copied.
- Settings › Devices › Display: pair a TV found on the network with the code it shows, and pick the HDMI input the
  machine is on. The pairing's key is kept with the other secrets.
- An action "Switch the TV to this device", which can go on a chord, and a switch to do it by itself when openSU moves
  to the TV or wakes. The TV is woken first when it is asleep.
- Volume: while openSU shows on the TV, the volume keys and Quick settings' slider change the TV's volume where the
  player chose that; the service reports the TV's level and takes volume up, down and mute.
