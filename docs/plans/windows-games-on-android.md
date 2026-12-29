---
id: 82
title: Windows games on Android: GOG, Epic and Steam through Wine and FEX
status: in-progress
created: 2026-11-19
---

# Windows games on Android: GOG, Epic and Steam through Wine and FEX

Asked 2026-11-19: GOG and Epic games on Android, and local Steam play there through fumarole, all
run by Wine with FEX emulating x86. Today Android has no Steam, Epic or GOG at all
(`docs/project-state.md`): `legendary` and `gogdl` are Python programs that do not run there
(`library::cliStoresRun`), and the Steam client does not exist for it.

## Parts, in the order they are built

1. **Steam games through fumarole on Linux.** openSU starts an owned Steam game's Windows build
   with `fumarole launch` (its own `steamclient.dll` under Wine, cloud sync before and after)
   instead of the isolated Steam client, for a game that needs no Steam Input or anti-cheat: the
   game is openSU's own child, with no kept virtual pads for a sandbox, the sound sink's
   environment reaching it and no client to hide. Windows builds only until fumarole has a native
   `steamclient.so`. It is where fumarole is verified today, and every later part reuses it.
   How it is built:
   - fumarole's installs are Steam games (`Source::Steam`, `steam:<appid>`, so art, saves and
     profiles follow the app id): `library::steam` reads fumarole's records
     (`fumarole installed --json`, state `installed`, os `windows`) beside Steam's library
     folders, and a game Steam has installed stays Steam's.
   - Its launch is `fumarole launch <appid>`; `wine::prepare` adds `--wine <runner's wine>` from
     Settings › Wine, as it adds GOG's and Epic's runner. fumarole keeps its own prefix per app and
     syncs the cloud before and after, waiting for Wine. It runs as openSU's own process, not
     through Steam's handoff (`Handoff::start`), watched by the `fumarole launch <appid>` command
     line (`processHint`).
   - The `fumarole` program is found on PATH; without it the records are not read. fumarole's
     `tools.fumarole_tools.install` puts it in `~/.local/bin`.
   - Shown 2026-11-19: Zuma Deluxe (3330), installed only by fumarole, started from openSU's search
     ran in openSU's game scope through GE-Proton, showed a window and closed from the Guide.
     Snakebird and Upload Labs are installed by Steam here too, so they stay Steam's.
   - Left: a remote guest's pad moving a fumarole game's menu; closing from the Guide stops the
     scope, fumarole with it, so that session's saves go up at the next launch's sync instead.
2. **GOG and Epic downloads without Python.** A C++ downloader per store in openSU: GOG's
   content-system v2 manifests and Epic's chunked manifests, signed in with the tokens openSU
   already holds (`gog-token.json`, Legendary's). It replaces `gogdl` and `legendary` on every
   platform, so the desktop drops its Python dependency too and Android gets the same code.
   - GOG's Windows builds, 2026-12-25: `gog::ContentDownload` installs, updates and repairs them, on every
     system; gogdl is no longer asked for one. Flashback installed from the real GOG that day is, file by file,
     what gogdl had installed.
   - Epic, 2026-12-26: it is a program plugin (`plugins/epic/`, plan 211), which signs in, lists and
     installs the account's games by itself; shown with a made-up Epic only. It and `gog::ContentDownload` fill a
     folder through one routine, `content::fill`.
   - Left: a GOG game started without gogdl; GOG on Android; Epic's cloud saves, which
     Legendary still does; Linux builds, which are installers and stay gogdl's.
3. **The Android runtime.** A Wine build for Android (bionic) running natively on ARM64, with
   FEX's ARM64EC and WoW64 DLLs (`libarm64ecfex.dll`, `libwow64fex.dll`) emulating the game's
   x86-64 and x86 code inside it; DXVK and VKD3D-Proton over the device's Vulkan driver (Turnip
   on Adreno); a surface Wine draws into inside openSU's activity; the touch layer and pads
   feeding Wine's input. Downloaded at first use like the emulators, never shipped in the APK
   (`docs/plans/embedded-runner.md` for how runners are fetched).
4. **fumarole on Android.** fumarole built for Android ARM64, its Windows `steamclient.dll`
   inside the Android Wine, and `fumarole install` downloading the Windows depots there: a Steam
   game then installs and plays on the phone with no Steam client.

Parts 1 and 2 need no Android work and land first; part 3 is the long one and gates 4.

## Prior art to check before part 3

Each needs its licence and what it ships recorded in `docs/prior-art.md` before anything is
taken:

- FEX-Emu: the ARM64EC/WoW64 backend for Wine; upstream builds the DLLs.
- Winlator and its Bionic fork (Box64 or FEXCore ARM64EC containers), GameNative (Steam on Android
  through Wine), GameHub: how they build Wine for bionic, their X server and their driver packaging.
- Turnip (Mesa) builds for Adreno 7xx; the test phone is a Snapdragon 7 Gen 4 (SM7750,
  Adreno), Android 17, 8 GB.

## Known risks

- Wine ARM64EC is young: FEX's issue tracker has old games that need NX missing failing under it.
- 8 GB of RAM limits what runs; a game's own footprint plus Wine and FEX.
- Mali and other non-Adreno GPUs have no Turnip; they use the vendor's Vulkan driver, which DXVK
  may not run on.

## Resumed 2026-12-22

The user resumed all tablet work (MatePad BKY-W09), Windows games on the tablet itself included. The
runtime of part 3 is `~/repo/wine-android`, worked from this repo's session. Its open thread is
Zuma's Revenge: a run with 3-D acceleration on (its issue 0015), then the missing sound (0017), then
loading time (0014, FEX's memory-order emulation).

## First in line since 2026-12-24

The user went to play Hades on the tablet and openSU had nothing for it there (issue 525). Parts 3 and 4 are next, ahead
of more frames for Hades: the engine moves from wine-android's test app into openSU, with Install and Play on the
game's page.

### How it is built

- The APK from GitHub carries fumarole for arm64 as `libfumarole.so`, a program: Android runs only what lies in the
  app's native library folder. Its Windows files are among the assets and `RunnerEnvironment.applyFumarole` names its
  folders. `installLayout` finds it on Android 12 or newer; without it no Steam is offered, as in Google Play's build,
  which may not fetch a Wine.
- The Wine is a runner like GE-Proton (`library::ge_proton`, `library::wine::android`): `wine-android-<version>-<revision>`
  from wine-android's releases, unpacked under `<data>/wine/runners`. A launch puts its DXVK in fumarole's prefix.
- `Launches` gives a program ending in `/libfumarole.so` to `WindowsHost`, which binds `WindowsGameService` in the process
  `:windows` and lays the picture it hands back (a `SurfacePackage`) under the shell's own layer. Wine's side joins the
  prefix first, then `fumarole launch … --desktop openSU,1920x1080,android` runs. Touches, keys and pads arrive at the
  shell, and `GameInput` passes on what is the game's. Back and the pad's Guide open the Guide menu over the game;
  closing it ends fumarole with SIGTERM, which ends the game and uploads the saves, with 20 seconds before the process
  is killed.
- `WineDesktop.java` (LGPL) is fetched into the staged project from a pinned commit of the Wine fork
  (`tools/package/android/windows_games.py`).

- A paired computer's Steam game that this device could install itself has **Install here** on its page while Steam is
  not signed in here; it opens the sign-in.
- Pads: `WineDesktop` writes them to the prefix and the fork's `winebus.sys` hands them to the game.

Shown 2026-12-24 on the MatePad: Hades installed with Install (11.9 GB in 6 min 23 s, taken from the PC: plan 526), its
saves came from Steam's cloud, Play asked which build to start and reached the game's menu in about 55 s, and Quit by
touch came back to openSU. Found there: 527, 528.

Left: GOG and
Epic (part 2); per-game choices such as Hades' Vulkan build.
