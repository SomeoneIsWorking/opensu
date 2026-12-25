---
id: 541
title: Wine cannot be downloaded while GitHub's hourly limit is used up, and the message about it is odd
status: investigating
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

Fix: when the API refuses for its limit, `EmulatorRelease::latestByTag` reads the newest release from GitHub's own pages
(`src/library/release_pages.*`), which the limit does not cover; the download is still checked against its published
checksum. Wine, GE-Proton, umu-launcher, MAME's romset list and openSU's own update come this way. The first three were found on the live pages on 2026-12-25.

The waiting card now says "Downloading Wine 11.22-3 first" with its progress, and a failure is one sentence with its reason:
"Could not download Wine: ...". The user finds "Wine, which runs this game" cryptic, so that wording is gone.

Emulators still depend on the API: their versions are told apart by its ids.

Left: the card and a download on the phone.
