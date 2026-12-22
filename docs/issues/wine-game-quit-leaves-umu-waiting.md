---
id: 381
title: A Wine game that quits itself leaves openSU in game while umu.exe waits
status: open
created: 2026-12-20
updated: 2026-12-22
---

# A Wine game that quits itself leaves openSU in game while umu.exe waits

Seen 2026-12-20 on the Fedora host, streaming Elden Ring to the Ally: after the player chose Return
to Desktop, `eldenring.exe` was gone but Proton's `umu.exe` and its `proton run` kept running for
minutes, so openSU still read the game as running and the stream stayed up until
`/game/close`. The prefix's shared session (`cscript` holder, `xalia.exe`, `tabtip.exe`) was
still up in the same wineserver.

Deferred to the umu work, as the player decided: plan 374 (no holder) and plan 375 (no umu) remove
the pieces involved; recheck there.

Read against plan 375 on 2026-12-22: its launch is `wine game.exe`, with no umu-run, container,
Proton script or holder, so no `umu.exe` is left to wait and the game's own end is the end openSU
sees. It is not built yet. The plan keeps GE-Proton and Steam's Proton selectable through umu, so a
game set to one of those can still show this until that choice goes.

Recheck once the own build launches games: quit a Wine game from its own menu (Elden Ring's Return
to Desktop) and read `/state`: `inGame` turns false within seconds, with no `/game/close`.
