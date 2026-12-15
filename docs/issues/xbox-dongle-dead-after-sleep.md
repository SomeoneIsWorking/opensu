---
id: 298
title: Xbox dongle present but dead after a long sleep
status: investigating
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

Cause, found 2026-12-15 in the PC's journal: not system sleep (the PC almost never suspends) but the dongle's own USB
autosuspend. The fork, based on medusalix/xone, suspends the radio 60 s after the last controller leaves and relies
on wake-on-wireless to resume it; in the failures (boots of 2026-12-06 and 2026-12-12) the next dongle event after
the suspend is the replug, with no resume before it, so the driver's resume never ran. The maintained xone
(dlundqvist/xone) turns the dongle's autosuspend off (b165dbc, 295a992) and fixes the same symptom after system sleep
on the same dongle (#185 traffic routing after wake-on-wireless, #184 `reset_resume`, #244). The fork now sits on it
(branch `maintained-rebase` of SomeoneIsWorking/xone); an uncommitted 2026-12-10 change that reset the device on a
failed resume was dropped, no resume having failed. Not yet shown on the PC: installing the module needs root; the
install and proof steps are in the fork's `docs/issues/dongle-dead-after-idle.md`.

openSU's side (2026-12-15): Devices › Controllers shows a suspended dongle as Not working and says to
replug it (plan 297).

Shown on the PC 2026-12-15 with the fork's `maintained-rebase` installed (`setup.sh install`, 0.5.8-45-gdc21c34):
after a replug the dongle is on `xone-dongle`, a controller connects, and the user turns it off through `power_off`
without root. The dongle's `power/control` is `on` and `runtime_status` `active`: the maintained driver sets
`.supports_autosuspend = false`, so the runtime suspend behind this issue never runs. That avoids the failure; it
does not make a resume work. A failed install left the dongle unbound first (the fork's
`docs/issues/dongle-left-unbound-on-install.md`, fixed in its `setup.sh`).
