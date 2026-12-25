---
id: 541
title: Wine cannot be downloaded while GitHub's hourly limit is used up, and the message about it is odd
status: resolved
symptom: Get Wine on the phone shows "Wine, which runs this game · Could not check for Wine" with Try again
state_items: []
tags: [wine, android, downloads, wording]
created: 2026-12-25
updated: 2026-12-25
---

Seen on the phone on 2026-12-25 (0.7.2-856). The user finds the message weird: two unrelated halves joined by a dot, with
no reason and nothing to do about it.

Cause: openSU asks `api.github.com` for the newest Wine. That API allows 60 requests an hour for one internet connection, shared
by every device and program behind it, and here it was used up until 11:01.

More of the same: one start of openSU asks about 19 projects one by one, on every device, and hidden test runs keep nothing
from the last one. A question answered "unchanged" (304) is counted too without an account, tried on 2026-12-25; the kept
listings (234) saved transfers, not requests.

Fix, the user's idea of another host: `tools.release_index` asks for every project once with an account and publishes
the answers as one file on the `release-index` branch. `EmulatorRelease::latest` reads that file first
(`src/library/release_index.*`) and asks the API only when the file is over three days old or lacks the project. Downloads
still come from each project's own address and are checked against its checksum. The file is unsigned: it can only name
files under the addresses the signed sources allow.

An earlier fix the same day read GitHub's release pages instead; it is gone, since their layout is not a contract.

The waiting card now says "Downloading Wine 11.22-3 first" with its progress, and a failure is one sentence with its reason:
"Could not download Wine: ...". The user finds "Wine, which runs this game" cryptic, so that wording is gone.

`release-index.yml` makes the file every six hours, which the user allowed on 2026-12-25 as an exception to running nothing
on a schedule.

Seen on the MatePad on 2026-12-25 (0.7.2-925): the card says "Downloading Wine 11.22-3 first" with its progress, and the
download finished. The phone runs the same code and was not looked at.
