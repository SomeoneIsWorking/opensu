---
id: 374
title: A Windows game no longer waits ~9 s for openSU's own Wine session warm-up
status: planned
created: 2026-12-19
---

# A Windows game no longer waits ~9 s for openSU's own Wine session warm-up

Asked 2026-12-19 (Fedora): the user is annoyed that Wine needs a warm-up at all. First of three
plans that build on each other: this one, then [proton-without-umu](proton-without-umu.md) (375),
then [wine-as-translation](wine-as-translation.md) (376).

## Measured (the Ally, 2026-12-19, GE-Proton11-19, fumarole's prefix)

| Run | Time |
|---|---|
| Play on bit Dungeon II to openSU's session ready, umu and Proton | 12 s |
| `umu-run cmd /c exit`, cold: container, Proton's script, Wine | 3.0 s |
| a second `umu-run` while the first runs | 21 s: it waits for the first |
| the same Wine, run directly, cold | 0.85 s |
| the same Wine, a second program with wineserver up | 0.15 s |

Of Play's 12 s, umu and Proton are 3 s. The other ~9 s is openSU's own: the session holder
(`library::wine::protonSession`, fumarole's prefix session) runs `cscript` with a script that runs
`wineboot` again after Proton has booted the prefix, and the launch waits for its ready line. The
holder exists because a second umu-run blocks until the first ends, so games share one session.

## Design

1. **Measure the holder's parts once**: Proton up, `cscript` up, `wineboot` done, ready line, each
   logged with its time since start, so the 9 s is split by evidence.
2. **The session is ready when Proton is.** The holder runs no `wineboot` of its own and signals ready
   as soon as it runs inside Proton's booted prefix, with the lightest program that can hold it.
3. **The first game is the session.** Where nothing else runs, the game starts in the session's start
   rather than after it, so the first game pays umu's 3 s once. A later game joins as now.
4. **One shape for openSU and fumarole.** Both sessions go through `launch::SharedSessions` with the
   `wine` owner, so the change lands once.

## Check

On the Ally from a cold openSU: Play on bit Dungeon II shows its window in about umu's 3 s plus the
game's own ~6 s, the log splitting the stages; DXVK is in use; a second Windows game starts beside
the first in the same session.
