---
id: 374
title: openSU's own Wine build runs Windows games in one layer, with no container or warm-up
status: planned
created: 2026-12-19
---

# openSU's own Wine build runs Windows games in one layer, with no container or warm-up

Asked 2026-12-19 (Fedora): the user is annoyed that Wine needs a warm-up at all, and that the
container start and Wine's service start exist. Then: no extra layers; a Wine build of openSU's own,
the way GE-Proton is one, that is one thing started once, if that is what it takes.

Running Proton's bare `wine` was tried before and lost DXVK and other fixes (fumarole's
`proton-runner-without-dxvk.md`, `docs/guide/wine.md`): there DXVK comes from Proton's launch script
and umu's container, two layers beside Wine. Here it is part of the Wine build itself.

## Measured (the Ally, 2026-12-19, GE-Proton11-19, fumarole's prefix)

| Run | Time |
|---|---|
| Play on bit Dungeon II to openSU's session ready, umu and Proton | 12 s |
| `umu-run cmd /c exit`, cold: container, Proton's script, Wine | 3.0 s |
| a second `umu-run` while the first runs | 21 s: it waits for the first |
| the same Wine, run directly, cold | 0.85 s |
| the same Wine, a second program with wineserver up | 0.15 s |

## Design

1. **One Wine build, openSU's own.** A fork pinned by revision (`SomeoneIsWorking/wine-opensu`, from
   GE-Proton's Wine tree and patches), built in the shared Ubuntu 22.04 build image (`release`), so
   it runs on any host with glibc 2.35 and carries the libraries it needs next to itself, as
   GE-Proton's `files/lib` does. Wine is LGPL: the fork is a pinned submodule built into the
   product, never copied into openSU's files.
2. **DXVK, VKD3D-Proton and dxvk-nvapi are Wine's builtin DLLs.** Their PE builds are installed in
   the build's `lib/wine/*-windows` in place of wined3d's `d3d9`, `d3d10core`, `d3d11`, `dxgi` and
   `d3d12`, so every prefix uses them with no overrides and no setup step. The rest of what Proton's
   script sets per launch (fsync, large-address-aware, its environment defaults) becomes the build's
   defaults.
3. **Per-game fixes in the prefix, once.** The fixes umu's protonfixes apply (winetricks verbs,
   DLL overrides, environment) are applied by openSU's prefix owner when the game is installed or
   its fix data changes, from the same umu database openSU already keeps; launch applies nothing.
4. **Launch is `wine game.exe`.** No umu-run, pressure-vessel, Proton script, holder or explicit
   `wineboot`. A new prefix boots once when it is made. Games in one prefix share Wine's own
   wineserver, so two run at once with no session of openSU's; `protonSession`, the `cscript`
   holder and fumarole's prefix session are deleted.
5. **One runner for openSU and fumarole.** fumarole runs the same build with the same launch, so a
   Steam game and a GOG or Epic game start the same way. GE-Proton and Steam's Proton stay
   selectable in Settings › Wine through umu for a game that needs them, until the own build has
   run the library's games; Automatic picks the own build.
6. **Kept current.** The fork follows GE-Proton's releases; openSU downloads its release like
   GE-Proton's today (`library/ge_proton`'s owner, checksummed), and macOS keeps
   `SomeoneIsWorking/geproton-mac` until the same fork builds there.

## Later: Wine as translation, with no start of its own

The user's aim (2026-12-19): Wine should not start at all; it should translate, like a DLL. What
starts today is `wineserver`, which emulates the NT kernel's objects in a process of its own, then
`services.exe` and `explorer.exe` (the service manager and desktop): 0.85 s cold on the Ally, 0.15 s
once up. Wine already translates part of it: Windows threads and processes are Linux ones, ntsync
(Linux 6.14+) makes NT sync objects a kernel driver, and recent Wine reads window and queue state from
shared memory. In the own build, after steps 1 to 6, each concept the server still holds is
translated to its Linux counterpart, one at a time, until no server is left:

| NT concept the server holds | Linux translation |
|---|---|
| handles, duplicated between processes | file descriptors passed with `SCM_RIGHTS`, `pidfd` for processes |
| named objects (mutexes, events, sections) | ntsync objects and `memfd` shared memory, named under the prefix |
| registry, with change notices | the prefix's registry files read in each process, file locks, `inotify` |
| windows, their owners and message queues | shared memory between the prefix's processes |

`services.exe` and `explorer.exe` start only when a program asks for a service or the desktop. Each
step is measured against the 0.85 s above, and a game class it breaks (anti-cheat, multi-process
launchers) holds that step back.

## Cost

The fork is upkeep that GE-Proton and umu now carry for openSU: rebasing on each GE-Proton release,
building DXVK, VKD3D-Proton and dxvk-nvapi at the versions that release pins, and following
protonfixes' data. Each release is a build in the shared image and a run of the check below; a
release that breaks a game holds openSU's pin on the previous build.

## Check

On the Ally from a cold openSU: Play on bit Dungeon II shows its window in about the game's own
time, the log showing one `wine` process and no umu-run; DXVK is in use (`DXVK_HUD` or its log);
a second Windows game runs beside it; a game with a protonfix runs; Roboquest (the wined3d report of
2026-12-07) looks right; the same on Fedora.
