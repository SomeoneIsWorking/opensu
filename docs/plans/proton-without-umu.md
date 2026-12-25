---
id: 375
title: openSU's own Wine build runs Proton's games in one layer, without umu or its container
status: in-progress
created: 2026-12-19
---

# openSU's own Wine build runs Proton's games in one layer, without umu or its container

Asked 2026-12-19 (Fedora): no extra layers; a Wine build of openSU's own, the way GE-Proton is one,
that is one thing started once. Second of three plans: after
[wine-session-warm-up](wine-session-warm-up.md) (374), before
[wine-as-translation](wine-as-translation.md) (376). Running Proton's bare `wine` was tried before and
lost DXVK and other fixes (fumarole's `proton-runner-without-dxvk.md`, `docs/guide/wine.md`): there
DXVK comes from Proton's launch script and umu's container, two layers beside Wine. Here it is part
of the Wine build itself.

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

## Progress

- 2026-12-22, Fedora, a trial with GE-Proton11-19's own binaries before any fork is built: its
  `files` tree copied, DXVK, VKD3D-Proton and dxvk-nvapi given the marker `winebuild --builtin` writes
  and put in `lib/wine/*-windows`, then `bin/wine` run on the host with no umu, container, Proton
  script or override. In a new prefix a 64-bit test program got D3D9 and D3D11 devices from DXVK 3.2.1
  and a D3D12 device from VKD3D-Proton 3.2.0, and `wined3d` was never loaded. It ran cold in 3.3 s
  under a load of 30, where `umu-run cmd` took 6.8 to 9.0 s.
- The Unix side's only libraries outside Wine's own folders are the build's FFmpeg and Piper
  (`lib/x86_64-linux-gnu`), so the build needs a search path to them of its own.
- 2026-12-22: the runner's repository exists on Fedora only, `~/repo/wine-opensu`, with no remote and
  nothing built from it yet. `build` compiles GE-Proton's patched sources in the shared image and
  `repack` lays out GE's binaries the same way; its `docs/launch-defaults.md` says where each thing
  Proton's script and protonfixes do goes.
- Seen in the same trial tree, still by hand: 32-bit Direct3D 9, 11 and 12; H.264, AAC, WMV and WMA
  through the build's own FFmpeg (this GE has no GStreamer); Mono and Gecko; writing into a child
  process, which SteamStub's shell needs; ntsync on Fedora. The Ally has no `/dev/ntsync`, so there
  it needs fsync turned on.
- A Proton-made prefix links 1318 files into the runner that made it, so it stops working once that
  runner is removed: openSU has to adopt the prefix, replacing those links, before the build runs there.
- GE's binaries need glibc 2.38; only the source build reaches the 2.35 the design asks for.
- Protonfixes did not run then either ([405](../issues/protonfixes-never-run.md)).
- 2026-12-22, Fedora: `repack` makes a runner from the repository, and its own check passes (Direct3D 9, 11 and
  12, DirectDraw, H.264 and AAC, Mono, Gecko, fonts; 64- and 32-bit). Two faults were fixed on the way: Proton's
  Wine starts every process after the first through two 64-bit files in `lib/wine/i386-unix`, which were left out,
  and D7VK, looking for Wine's own `ddraw_.dll`, loaded itself.
- The same day Flashback (GOG) ran on it, started by a hidden openSU on a copy of the config and prefix, past its
  launcher into the opening film, on DXVK. openSU took it for plain Wine and so made a new prefix beside Proton's.
  Play to window took 34 to 42 s, 28 to 35 of them making that prefix; with umu in the existing prefix it took
  19.9 s (one run). The machine was busy (load 15 to 30), so these say nothing about which is faster.
- 2026-12-22: openSU's side stands, as an option Automatic never picks. A folder `wine-opensu-<version>` in its
  runners is a runner of its own; it runs in the prefix Proton made, taken over first (`library/proton_prefix`);
  the per-game fixes come from the runner's `share/wine-opensu/fixes.json` (`library/game_fixes`), the prefix's
  part once. A GOG or Epic game starts with the runner's `wine`; Steam's games keep Proton until fumarole follows.
- Shown on Fedora with Flashback in one copy of the player's prefix, started by a hidden openSU, frames looked at:
  the takeover removed 1698 files and the game played its film; the next start went straight to it; then
  GE-Proton through umu took the same prefix back and played it, and the runner took it over again.
  From Play to the first window, the machine shared with other builds (load 7 to 12): 30.5 s for the start that
  takes over, 26 of them Wine setting the prefix up; 5.4 and 5.6 s after that; 22.1 s for umu's start that takes
  it back.
- The same run with a fix each: registry entries (GTA V's) and a winetricks verb (`openal`) went into the prefix
  at the first start and not at the second. Closing the game during a long download ended it.
- What the plan's design asked for and is not so: a held session stays, as Wine ends its services with the last
  program and each start would pay for them; it costs 2.3 s and needs no umu.
- The start that takes a prefix over had no controllers: Wine starts `winebus` before its setup has put
  `winebus.sys` back, so it fails with error 2 for that whole session. The session now sets the prefix up,
  ends that Wine and holds the next one (`library/wine.cpp:ownBuildSession`).
  Seen after it: in the start that takes over, Wine opens a virtual Xbox 360 pad and its buttons skip
  Flashback's film and go through its menus to a new game.
- 2026-12-23, Fedora: Play to Flashback's first window, twelve starts in one copy of the prefix, two of each
  runner in turn. Nothing else of the build queue ran, but the machine was not quiet (load 13 to 21):

  | Start | openSU's own Wine | GE-Proton through umu |
  |---|---|---|
  | settled | 7.4, 5.9, 6.5 s | 19.6, 10.5, 33.8 s |
  | the first after the other runner | 31.8, 34.5, 48.3 s | 16.6, 19.7, 14.0 s |

  Taking a prefix over is the one start where the own build is slower: Wine sets the whole prefix up and boots
  again.
- The same day the pad started a new game and reached the first level's tutorial in the start that took the
  prefix over, with sound. Walking in the level was not shown.
- 2026-12-23, Fedora: Steam games fumarole runs start under the own build too, when it is picked in Settings.
  fumarole's prefix is taken over first and handed back when GE-Proton is picked. In one copy of the
  player's prefix I Am Fish (SteamStub, 64-bit), which never starts under umu, reached its main menu with sound, and
  so did Snakebird (32-bit). Snakebird then started under GE-Proton through umu in the same prefix, twice, and under
  the own build again. The player's own prefix was not touched. Three faults were fixed on the way, all in fumarole
  (its issue 16).
- The first source build is done and runs the same two games. It needs glibc 2.35 and lacks the PipeWire driver
  that GE-Proton's build has.
- Play to the first window, one start each unless said, the machine busy (load 7 to 31):

  | Start | GE's binaries repacked | built from source | GE-Proton through umu |
  |---|---|---|---|
  | I Am Fish, settled | 11.0 s | 9.8 s | does not start |
  | I Am Fish, taking the prefix over | 60.3 s | 48.8 s | does not start |
  | Snakebird, settled | 7.6 s | 6.4, 6.9 s | 11.5 s |
  | Snakebird, the first after the other runner | 37.7 s | not run | 32.8 s |

- 2026-12-23: openSU ships the fixes itself (`assets/game-fixes.json`), so a Steam or added game gets Steam's fix by
  its app id under the own build and under GE-Proton; the repository's `tools/fixes.py` writes that file.
- 2026-12-25, Fedora, runners built from source with openSU's file dialogs (revisions 3 and 4), hidden, in copies of
  the player's prefix, started through fumarole: Snakebird and I Am Fish to their menus and Celeste, a .NET game, to its
  title screen, each with sound and looked at. A program that asks for a file, an item or a folder gets openSU's chooser
  and its answer, 32 and 64 bit. The release archive is made (330 MB) and unpacks to the same files.
- The start that takes the prefix over had its session up after 11.2 to 19.3 s, on a busy machine.
- 2026-12-25, revision 4, hidden, in a copy of the player's prefix: a virtual pad took I Am Fish from its save into its
  third level, with sound, looked at. The same presses reached the level under revision 5.
- Still open: times on a quiet machine, a GOG start through gogdl since the takeover was written, publishing the repository and its release.
