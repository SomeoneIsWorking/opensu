---
id: 374
title: A Windows game starts with no container, launch script or warm-up
status: planned
created: 2026-12-19
---

# A Windows game starts with no container, launch script or warm-up

Asked 2026-12-19 (Fedora): the user is annoyed that Wine needs a warm-up at all. Then: the container
start and Wine's service start should not exist, rather than being started earlier.

## Where the time goes (the Ally, 2026-12-19, bit Dungeon II through fumarole, GE-Proton11-19)

| Stage | Time | Owner |
|---|---|---|
| umu-run: steamrt4 check, pressure-vessel container, Proton's launch script | ~3 s | umu-launcher |
| `wineboot`, services and desktop in the prefix, the `cscript` holder ready | ~9 s | `library::wine` `protonSession`, fumarole's prefix session |
| Game started to its window | ~6 s | the game (Adobe AIR) |

The same Wine in the same prefix (`fumarole/prefix/pfx`), run directly on the host with no container,
launch script or `wineboot`: the first program in **0.85 s** with wineserver cold, the next in
**0.15 s** with it up. Wine itself is not the cost; the layers around it are.

## Design

1. **No container on a host that has the libraries.** openSU OS and Fedora carry what the runners
   need (32-bit included since opensu-os issue 29). There openSU and fumarole run the runner's
   `files/bin/wine` directly; umu-run and pressure-vessel are used only where a check of the runner's
   libraries against the host fails, and the log says which and why.
2. **No prefix work at launch.** What Proton's launch script does on every start (prefix version
   check and upgrade, DXVK and VKD3D-Proton DLLs, fonts, `steam.exe`) runs once, when a prefix is
   made or its runner changes, owned by one prefix owner shared by openSU and fumarole. Launch only
   sets the environment (`WINEPREFIX`, fsync, DLL overrides) and runs the game.
3. **No session holder.** With launch costing under a second there is nothing to keep warm:
   `protonSession`, the `cscript` holder and fumarole's prefix session are deleted, not kept beside
   the direct path. Wine's own server starts with the first game and exits after the last.
4. **Per-game fixes kept.** umu's protonfixes (per-game winetricks and environment) are the one thing
   the container path gives that the direct path does not; the fixes a game needs are applied by the
   prefix owner at install time from the same protonfixes data, so a game behaves the same.
5. **Measured.** Each launch logs the time from Play to the game's process and to its window; the
   check below is judged on those lines (`perf-units`).

## Check

On the Ally: Play on bit Dungeon II logs no umu-run, pressure-vessel, `wineboot` or session holder,
and its window shows in about the game's own time (~6 s) from a cold start; a second Windows game
starts beside it; a game that needs a protonfix (one from the installed library) still runs; the
same on Fedora.
