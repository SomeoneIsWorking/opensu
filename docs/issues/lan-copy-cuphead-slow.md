---
id: 360
title: Copying Cuphead from Fedora to the Ally looked slow
status: resolved
created: 2026-12-19
updated: 2026-12-25
---

# Copying Cuphead from Fedora to the Ally looked slow

Reported by the player (2026-12-19, Ally): copying Cuphead (steam:268910) from Fedora felt slow.
The Ally log shows files arriving one by one around 10:04 UTC, about one small asset bundle every
0.3–1.4 s (`[lan] steam:268910/... from fedora arrived whole`); throughput not yet measured.

Cause (2026-12-25): `src/lan/rom_import.cpp:RomImport::fetch` took one file at a time, and each file is at least two
requests on connections of their own, so a game of many small files spent its time on round trips, not on bytes. Four files
now come at once, and a single large file has its next chunks asked for ahead.

Shown between two paired hidden openSUs with 8 ms added to the link: a game of 301 files, 36 MB, took 24.3 s before and
4.7 s after, and arrived whole. Not timed with Cuphead over the Ally's Wi-Fi.
