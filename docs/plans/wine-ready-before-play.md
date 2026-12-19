---
id: 374
title: A Windows game pays only umu and Proton's own start, not openSU's session warm-up
status: planned
created: 2026-12-19
---

# A Windows game pays only umu and Proton's own start, not openSU's session warm-up

Asked 2026-12-19 (Fedora): the user is annoyed that Wine needs a warm-up at all; the container start
and Wine's service start should not exist. Running Proton's bare `wine` without umu was tried before
and lost DXVK and other fixes (fumarole's `proton-runner-without-dxvk.md`, `docs/guide/wine.md`): Proton's
launch script is what puts DXVK, VKD3D and its overrides in the prefix. umu and Proton stay.

## Where the time goes (the Ally, 2026-12-19, GE-Proton11-19, fumarole's prefix)

| Run | Time |
|---|---|
| Play on bit Dungeon II to the session ready (openSU's holder) | 12 s |
| then the game to its window | ~6 s (the game, Adobe AIR) |
| `umu-run cmd /c exit`, cold: container, Proton's script, Wine | 3.0 s |
| the same with `UMU_RUNTIME_UPDATE=0` | 3.1 s: the update check costs nothing |
| a second `umu-run` while the first runs | 21 s: it waits for the first to end |
| bare `wine cmd /c exit`, cold (no DXVK setup; not an option) | 0.85 s |

umu and Proton cost 3 s. The other ~9 s is openSU's own: the session holder
(`library::wine::protonSession`, fumarole's prefix session) runs `cscript` with a script that runs
`wineboot` again after Proton has booted the prefix, and the launch waits for its ready line. The
holder exists because a second umu-run blocks until the first ends, so games share one session.

## Design

1. **Measure the holder's parts once**: Proton up, `cscript` up, `wineboot` done, ready line, each
   logged with its time since start, so the 9 s is split by evidence.
2. **The session is ready when Proton is.** The holder does no `wineboot` of its own; it signals ready
   as soon as it runs inside Proton's booted prefix, with the lightest program that can hold the
   session (no `cscript` if a smaller one serves). Target: session ready in umu's own ~3 s.
3. **The first game is the session.** Where nothing else runs, the game starts in the session's
   start rather than after it, so the first game pays umu's 3 s once, not 3 s plus a holder.
   A later game joins the running session as now.
4. **One shape for openSU and fumarole.** Both sessions are the same code path (`launch::SharedSessions`
   with the `wine` owner), so the change lands once.
5. The remaining 3 s is umu and Proton's own; it is reported upstream with the measurement if a part
   of it (pressure-vessel's container setup) turns out to be avoidable there.

## Check

On the Ally from a cold openSU: Play on bit Dungeon II shows its window in about umu's 3 s plus the
game's own ~6 s, the log splitting the stages; DXVK is in use (its log or HUD); a second Windows game
starts beside the first in the same session.
