---
id: 381
title: A Wine game that quits itself leaves openSU in game while umu.exe waits
status: resolved
created: 2026-12-20
updated: 2026-12-23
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

## Cause and fix

Read in GE-Proton11-19's source on 2026-12-23: with `SteamGameId` set, which umu always does, Proton's
`umu.exe` does not wait for the game but for the last program of the prefix
(`umu_helper/umu.c`, `ProcessWineMakeProcessSystem`). openSU's session keeps a program there for as long as a
game runs (`library/wine.cpp:protonSession`), so the two wait for each other. It is every game under umu that
quits by itself, not Elden Ring's alone; fumarole's start their program without `umu.exe`.

`launch::ProtonWait` tells it: once a Windows program of the game's has run in its group, and for 3 s nothing
but `umu.exe` or `steam.exe` is left of them, the game has ended and openSU ends the launch.

Shown 2026-12-23 (Fedora, a hidden openSU on a copy, GE-Proton11-19 through umu): Quit in Nuclear Throne's own menu
ended `nuclearthrone.exe` while `umu.exe` waited on; within seconds openSU logged "has ended; Proton still waits for
its prefix", ended the group and the session, and the game was over with no `/game/close`.

Under openSU's own Wine build there is no `umu.exe`: a Windows game that closed itself there on 2026-12-23 turned
`/state`'s `inGame` false within seconds.
