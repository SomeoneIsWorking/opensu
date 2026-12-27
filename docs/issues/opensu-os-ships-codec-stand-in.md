---
id: 597
title: openSU OS ships Fedora's stand-in for the H.264 codec
status: open
symptom: On openSU OS, a program that decodes H.264 with openh264 fails, such as Returns HD in Country-Box
created: 2026-12-27
updated: 2026-12-27
---

# openSU OS ships Fedora's stand-in for the H.264 codec

Seen on the Ally 2026-12-27 while tracing issue 596; the player confirmed it runs openSU OS.

Cause: `opensu-os/Containerfile` builds on Fedora Kinoite, which has `noopenh264`: `libopenh264.so.8` with the entry
points and no decoder. The image never replaces it.

Next: the device gets the real `openh264` (Fedora's Cisco repository, or Cisco's own build). Cisco's patent licence
covers a copy the device downloads from Cisco, so check whether the image may carry it or must fetch it on first start.
