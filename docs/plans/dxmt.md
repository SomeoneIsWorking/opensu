---
id: 126
title: Direct3D on the Mac through DXMT
status: in-progress
created: 2026-12-01
updated: 2026-12-24
---

# Direct3D on the Mac through DXMT

Status: planned.

Asked by the player (2026-12-01, Mac):

start the work on DXMT, perhaps as one thing with DXVK though that is not necessary; Xcode is
installed on the Mac and the `mac-rc` agent is there to talk to.

What it is: Windows games on macOS run through openSU's Wine runner; DXMT translates Direct3D
10/11 to Metal directly, where DXVK goes through Vulkan and MoltenVK. The "one thing" is a single
Direct3D layer openSU ships as a download (never bundled), DXMT where it covers the game and DXVK
where it does not; one combined build is optional.

Work runs on the Mac through the `dxmt-mac` session, which owns geproton-mac and the Mac-side
runs; openSU's source stays with the Fedora session. Xcode is installed there. The player
(2026-12-05, Mac, relayed by `mac-rc`): an agent can be started for DXMT or other work there, working with the opensu agent.

To settle first: which Wine the Mac runner uses and how its D3D is provided now, DXMT's licence
and build (Xcode, its Wine requirement), and which games prove it ([Dust: An Elysian
Tail](../issues/mac-dust-elysian-tail-does-not-run.md) is the first candidate if it is a D3D
game, and the D3D11 game [mac-wine-embed](mac-wine-embed.md) asks for).

## What DXMT is (read 2026-12-01 from github.com/3Shain/dxmt)

- LGPL-2.1-or-later, Copyright Feifan He for CodeWeavers. Copyleft: our fork may be pinned and
  its build shipped as a download, its code never copied into openSU's files. openSU bundles no
  runner (Wine, DXMT or DXVK); it downloads them.
- Direct3D 10 and 11 only, to Metal. Releases: `dxmt-v0.80-builtin.tar.gz` (2026-04-23), Windows
  PE DLLs plus `winemetal.so`, a Wine unixlib, so it is built against a Wine build (Wine 8+).
- Build: macOS, Meson 1.3+, LLVM 15 exactly (headers and static libs; x86_64 for a Wine build),
  Xcode 16+ with the Metal toolchain, a mingw cross compiler, a Wine build tree.

## Where it stands (2026-12-01, read on the Mac through `mac-rc`)

The Mac runner openSU uses, GE-Proton11-12-macos-x86_64, is built by our own
`SomeoneIsWorking/geproton-mac` (GE-Proton11-12's Wine for macOS on Apple silicon under
Rosetta 2), and it already carries DXMT (3Shain/dxmt `0df86108`): `d3d11`, `dxgi` and
`d3d10core` are DXMT's in both `x86_64-windows` and `i386-windows`, with `winemetal`, and Wine's
own are kept in `lib/wine/wined3d/`. No DXVK is in it: Direct3D 9 and older (Dust's XNA 4,
Zuma's DirectDraw/D3D7) go through wined3d on a legacy OpenGL context, which logs GL errors and
plays laggy (the player on Zuma, 2026-12-01: very laggy, and the balls don't rotate in software mode).
Step 1 shown 2026-12-01 by mac-rc: The Big Catch: Tacklebox (2985610, Unity 6, D3D11) runs on
DXMT embedded in openSU's window; Unity's log reads "Direct3D 11.0 [level 11.1], Renderer: Apple
M2", and the Metal HUD log gives about 120 fps (412 frames in 3.44 s, 7-13 ms frames). DXMT's own
logs (`<exe>_d3d11.log`, `_dxgi.log`) stayed empty at `DXMT_LOG_LEVEL=info`: the level's spelling
or buffering until exit is still to check.

## Steps

1. **DXMT shown.** A D3D11 game (The Big Catch: Tacklebox, Unity, 565 MB) installed on the Mac
   and played through openSU on the runner as it is: frames, and the DXMT log showing it drew.
   Done 2026-12-05 (`dxmt-mac`, openSU 0.6.0-751): DXMT's lines go to the game's log
   through Wine's debug output with no variable set ("Using feature level
   D3D_FEATURE_LEVEL_11_1"); the Metal HUD counter gives about 120 fps. `DXMT_LOG_LEVEL` takes
   trace, debug, info (the default), warn, error or none; with `DXMT_LOG_PATH` set, DXMT's own
   files stay empty because DXMT 0df86108 never flushes them (geproton-mac 08b0473, its README).
2. **DXVK beside DXMT in geproton-mac.** DXVK's `d3d9` (and `d3d8` through it) on MoltenVK in
   the same runner package, DXMT keeping D3D10/11; Dust and Zuma compared against wined3d.
   Which DXVK (2026-12-04): upstream DXVK 2.x requires `geometryShader`, which MoltenVK does not
   offer, so it is Gcenx/DXVK-macOS (zlib, the 1.10.x branch made for MoltenVK), release
   `v1.10.3-20230507`, `dxvk-macOS-async-v1.10.3-20230507.tar.gz` sha256
   `f67d99d0a8eeedd7d406b283a3df9f939b5965acb00efcb33d0c6235c195a516`, which has `x32/d3d9.dll`
   and `x64/d3d9.dll` (its `-repack-builtin` tarball has no `d3d9`). Only `d3d9` is taken; Wine's
   own is kept beside it as DXMT's script does. wined3d's Vulkan renderer was tried first on Dust
   and fails: it has no Direct3D 9 shader path ("shader_spirv_compile_shader Failed to compile
   shader, ret -5", then "No pipeline layout set").
   Decided by the player (2026-12-04, Mac, relayed by `mac-rc`) when the Mac's safety check
   stopped Wine running the prebuilt DXVK-macOS `d3d9.dll`: pivot to DXMT. DXMT has no
   Direct3D 9, so Dust's route under DXMT is open; asked of the player through `mac-rc`. Building
   DXVK-macOS's `d3d9` from source in our fork (no downloaded binary) remains possible if the
   player wants it.
   The player on the DXVK-macOS options (2026-12-04, Fedora session) did not trust them.
   Gcenx's DXVK-macOS, prebuilt or forked, is dropped. Then on Dust: it can stay broken as long as
   needed ([parked](../issues/mac-dust-elysian-tail-does-not-run.md)); DXMT work goes on.
3. **openSU downloads the runner** (it is put in place by hand now): a release of geproton-mac
   fetched by checksum by `WineRunners` on the Mac, as GE-Proton is on Linux.
   The whole runner is released (2026-12-05, `dxmt-mac`): geproton-mac
   `GE-Proton11-12-macos-1`, `GE-Proton11-12-macos-x86_64.tar.gz`, sha256
   `b00f93f36b1b038771c12bb36177c554e9426be716b8f0966485eb4fdecedb83`. Two things stop openSU
   using it: geproton-mac is private, so an anonymous download fails (making it public is
   the player's call), and its winemac reads `OPENSU_EMBED_SOCKET` where openSU, then named
   Painted Wall, set `PAINTEDWALL_EMBED_SOCKET`. `dxmt-mac` moves geproton-mac's ten `patches/macos` patches into
   commits on a `geproton-macos` branch of SomeoneIsWorking/wine (from fda79a58), with the
   rename and a build that leaves no home path in the binaries, and publishes `-2`.
   `GE-Proton11-12-macos-2` is out (2026-12-05): sha256
   `c1cce0b463b8931ce80775609f350ecf612ef3c63d02a90098bf5a7be81a7749`, from wine `geproton-macos`
   474d1f2f and geproton-mac c690294, licences and sources in `share/licenses/`. It reads
   `PAINTEDWALL_EMBED_SOCKET`; on the Mac it embedded The Big Catch: Tacklebox on DXMT at feature
   level 11_1, about 120 fps. Left: geproton-mac is still private (the player's call), and the
   first launch on a new runner stops behind a ".NET Framework Initialization Error" from wineboot's
   prefix update loading the Microsoft mscoree.dll in fumarole's prefix (fumarole's to fix).
   fumarole fixed that dialog (80f171d). `GE-Proton11-12-macos-3` is out (2026-12-05): sha256
   `44010346d7596df50f45303246b59500545c5ce310e6bcba45aaac94dde2bffd`, Wine c3d20419 (Cmd-Q quits,
   the window-close hang and the no-hostname prefix update fixed), DXMT 0df86108, FNA in `fna/`.
   2026-12-09: openSU takes the newest `GE-Proton*-macos-*` release itself (a15e947e) and its Wine
   page shows with Steam through fumarole alone; both need geproton-mac public, since the check is
   anonymous and the repository still answers 404 (the player's call). The rename back to `opensu`
   made openSU set `OPENSU_EMBED_SOCKET`, while released runners up to `-6` read
   `PAINTEDWALL_EMBED_SOCKET`: games show in a window of their own until a runner reads the new
   name (runner-mac asked). `GE-Proton11-12-macos-7` reads `OPENSU_EMBED_SOCKET`; on it Zuma's
   Revenge runs embedded in openSU on the Air (mac-rc, 2026-12-09). The player, 2026-12-09 (fedora
   session), on making geproton-mac public: it should be public. Public since 2026-12-09
   (go-public scan: no account names or home paths, only GitHub's CI path and documented default
   folders; MIT licence and AI note added, 444387f). Anonymously its release list answers 200 and
   the newest runner release is `-7`, so openSU's check can fetch it.

## XNA on DXMT, no OpenGL (2026-12-05, Mac, relayed by `dxmt-mac`)

The player: nothing should run under OpenGL, so wined3d is out; something like an OGLMT for native
OpenGL games would be nice but is not needed; the plan is both FNA in the Mac Proton and DirectX 9
in DXMT, which is hard work, and hard work rather than quick fixes is the point. Before that: Dust
running does not matter; fumarole, Proton, DXMT and XNA working do.

- No game runs through OpenGL on the Mac: wined3d is out.
- Windows XNA games under fumarole and the Mac runner reach Metal through DXMT, by two routes:
  1. FNA in the runner: XNA's `Microsoft.Xna.Framework` served by FNA built from source, its
     renderer on Direct3D 11 through DXMT. The redirect sits in fumarole's launch; its contract
     goes to fumarole's owner and this session before fumarole changes.
  2. A Direct3D 9 front end in our DXMT fork (`SomeoneIsWorking/dxmt`), pinned in geproton-mac.
- Dust: An Elysian Tail's Windows build is the XNA test case.
- The FNA route works (2026-12-05, `dxmt-mac`, the player tested it): Dust's Windows build on FNA
  26.12 and FNA3D's Direct3D 11 through DXMT on `GE-Proton11-12-macos-2`, sound clean, window
  switching working. geproton-mac 7f953e4 builds FNA and `fna-relink` (XNA references to FNA) and
  converts WMV videos to Theora; 6fb89e5 builds FNA's natives with SSE, since x87 under Rosetta
  made FAudio crackle. SDL is our fork's `geproton-mac/release-3.4.22`.
  - The redirect belongs to fumarole's launch, the runner supplying the pieces: FNA's files
    (`dist/fna`) beside the game's exe, its XNA assemblies relinked, its WMV videos as `.ogv`,
    and `FNA3D_FORCE_DRIVER=D3D11 SDL_VIDEO_MINIMIZE_ON_FOCUS_LOSS=0`, all in an overlay so the
    install stays as Steam shipped it and `fumarole verify` passes. Built in fumarole d0b081f and
    shown on the Mac with runner `-3` (2026-12-05): the overlay's relinked files match the
    hand-tested ones, FNA3D draws on Direct3D 11, a second launch reuses it and `verify` stays
    clean. openSU runs `fumarole launch` as before; the first launch of such a game is
    slower while the overlay is built.
  - The player wants WMV videos played as they are, not converted (relayed by `fumarole-fedora`,
    2026-12-05): Wine's Media Foundation decoding (`winedmo`) on an LGPL FFmpeg limited to the
    WMV, VC-1 and WMA decoders, and a Media Foundation path for `.wmv` in our FNA fork's
    VideoPlayer; the runner stops passing `--disable-winedmo --without-ffmpeg`. Queued on the Mac
    after the window-close hang, `-3` and Direct3D 9's second step.
  - The player does not want game files rewritten (relayed by `dxmt-mac`, 2026-12-05): the
    relinked assemblies give way to a loader that sends XNA's references to FNA at run time.
    Built in geproton-mac f6c6806 (`fna/fna-launch.exe`): Dust runs from its unmodified files up
    to FNA3D on Direct3D 11. `GE-Proton11-12-macos-4` is out (2026-12-05) with it, and XNA games'
    WMV videos now play: Dust plays its 15 s splash and goes on.
  - Left: hitches on heavy scenes (12 of about 10,000 frames over 20 ms), likely .NET's 32-bit JIT
    using x87. A 64-bit stand-in for Dust's own `SteamWrapper.dll` is not built: the player's rule is
    no work specific to Dust. Dust stops at its WMV splash until the runner plays WMV
    (it may stay broken until then).
- OGLMT, OpenGL on Metal for native OpenGL games, is wanted but not scheduled.
- Order on the Mac, one build at a time: `GE-Proton11-12-macos-2`, then the FNA route, then
  Direct3D 9 in DXMT.
- Native FNA games on the Mac (Dust's macOS build bundles FNA3D on OpenGL 2.1) could run without
  OpenGL with a source-built FNA, FNA3D and SDL3 swapped in: current FNA3D draws through SDL_GPU,
  which is Metal on macOS. It is the FNA route's build for the other target. Keeping both OS builds
  of a game installed (perhaps the binaries can simply be swapped, keeping the older ones, the
  player, 2026-12-05, Mac) is fumarole's to build and went to its owner.

## Abandoned

The user, 2026-12-10, on Fedora (relayed by the fedora session): Mac work is abandoned.
Nothing further is done here.

## Resumed 2026-12-24

The user wants the Mac's Windows-game work continued (asked on the Mac, relayed by the wine-mac session). That session owns
the runner and DXMT; the work is tracked in geproton-mac `docs/plans/0008-mac-work-resumed.md`. openSU's side, the
embed socket's contract, is unchanged.
