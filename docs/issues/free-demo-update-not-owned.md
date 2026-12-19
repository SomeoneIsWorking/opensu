---
id: 361
title: A free demo fails to update because the account does not own the full game
status: open
created: 2026-12-19
updated: 2026-12-19
---

# A free demo fails to update because the account does not own the full game

Reported by the player (2026-12-19, Ally): a demo failed to update; the full game is not owned,
but the demo is free.

Ally log, 10:03 UTC: `[install:warn] DELTARUNE (Chapter 1 & 2 DEMO) (1690940) failed: app 1690940
is not owned by this account`. Steam gives a free app to any account through a free licence the
client requests (`ClientRequestFreeLicense`); fumarole asks only the account's licence list, so a
free app with no licence on the account is refused.
