---
id: 661
title: The Mac's Wine update takes an older version for the newest
status: resolved
symptom: openSU moves games from a newer Wine back to an older one and calls the older one the latest
state_items: [S066]
tags: [wine, mac, update]
created: 2026-12-30
updated: 2026-12-30
---

# The Mac's Wine update takes an older version for the newest

Seen in the log 2026-12-30 on the Mac, minutes after `wine-arm64-dfd2879-fex-829c048-dxmt-114b699` was published:
`wine-arm64-f8bd443-fex-829c048-dxmt-114b699`, published a day earlier, was called the latest and the games were moved to it.

Cause: `WineRunners::arrived` moved games to whatever the release list had last, and the list can be behind. Games now stay when the listed
release is older than one installed (`mac_wine` test).
