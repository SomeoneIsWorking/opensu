---
id: 97
title: fedora sounds busy with nothing running
status: open
created: 2026-11-26
updated: 2026-12-01
---

# fedora sounds busy with nothing running

Status: open, not investigated.

Reported by the player (2026-11-25): Fedora sounds like heavy CPU use although no
agents are working on it. Reported with a remote play session from fedora to the Ally,
so openSU's host side (capture, encode, the nested Gamescope) is the first suspect.

## Next

With Painted Wall idle on Home and again while hosting, sample per-process CPU (`pidstat -u 5`) and
Painted Wall's threads (`top -H -p`), and compare with Painted Wall closed.
