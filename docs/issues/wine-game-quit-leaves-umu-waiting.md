---
id: 381
title: A Wine game that quits itself leaves openSU in game while umu.exe waits
status: open
created: 2026-12-20
---

# A Wine game that quits itself leaves openSU in game while umu.exe waits

Seen 2026-12-20 on the Fedora host, streaming Elden Ring to the Ally: after the player chose Return
to Desktop, `eldenring.exe` was gone but Proton's `umu.exe` and its `proton run` kept running for
minutes, so openSU still read the game as running and the stream stayed up until
`/game/close`. The prefix's shared session (`cscript` holder, `xalia.exe`, `tabtip.exe`) was
still up in the same wineserver.

Deferred to the umu work, as the player decided: plan 374 (no holder) and plan 375 (no umu) remove
the pieces involved; recheck there.
