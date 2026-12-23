---
id: 432
title: The emulator update check that failed at start stays failed for a day
status: resolved
symptom: Settings says "libretro buildbot: the buildbot's listing cannot be read: Cou..."
state_items: [S026, S031]
tags: [emulators, network]
created: 2026-12-23
updated: 2026-12-23
---

# A failed emulator check waited a day

Reported 2026-12-23 on the Ally: the update check's row in Settings › Emulators showed that the libretro buildbot
could not be read.

openSU had started with the machine and asked at 16.6 s after boot; NetworkManager was connected at 18 s. Every lookup
failed ("Could not resolve hostname"). The release listings kept their last answers, the buildbot's has none.

Cause: `EmulatorDownloads::checkWhenDue` set the next check a day ahead before it knew how this one ended, so the
failure stood until the next day, a restart or a check by hand.

Fix: a check that ends with failures is due again after 15 s, doubling up to the day (`EmulatorDownloads::checkEnded`).
Shown by `emulator_flow_test` with a release host that answers only later; not yet seen at a start of the Ally.
