---
id: 298
title: Xbox dongle present but dead after a long sleep
status: open
symptom: after the PC sleeps for about an hour and wakes, the dongle is still listed but controllers do not work until it is unplugged and replugged
state_items: []
tags: [input, xone, sleep]
created: 2026-12-15
updated: 2026-12-15
---

# Xbox dongle present but dead after a long sleep

Reported 2026-12-15 (Fedora PC, xone fork): sometimes, after the PC sleeps for an hour or so and
wakes, the dongle looks present but nothing works until it is replugged. The user suggests
reproducing it by simulating that state (dongle enumerated, radio not working), e.g. a
suspend/resume or USB autosuspend cycle. Possibly related to the driver fork's
`dongle-led-no-blink-on-pairing` issue (no blink after an autosuspend/resume).

Owner: the driver fork's suspend/resume path. openSU should also show the dongle as not working
rather than present (plan [297](../plans/xbox-dongle.md)).
