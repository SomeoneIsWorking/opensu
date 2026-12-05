# How the runners and the Direct3D layers stack

Asked 2026-12-05 (Fedora): "What I'm not sure of is how to do the layering / painted-wall is its
own thing using fumarole / fumarole has a macOS version okay / But the macOS version has Windows
Steam libraries for proton work / Proton with a macOS version / DirectX with DXVK and DXMT but we
also have plans for adding Mali support to DXVK so I was thinking why not unify the common DX part
and split the remaining / Needs an investigation maybe". And: "Also like GEProton support for
macOS + Silicone, I don't know what state this is in".

## The stack

1. Painted Wall: library, launch, input, the game's picture. Every platform.
2. fumarole: installs Steam games and stands in for Steam inside the prefix (its Windows
   `steamclient.dll`). Linux and macOS; Android planned (windows-games-on-android.md).
3. The runner, one Wine build per system: GE-Proton on Linux; geproton-mac on macOS (x86_64 Wine
   under Rosetta 2, dxmt.md); a bionic Wine with FEX on Android (planned).
4. Direct3D translation, one per GPU API: DXVK (Direct3D 8 to 11) and VKD3D-Proton (12) on Vulkan,
   for Linux and Android, Mali included; DXMT (Direct3D 10 and 11, its 12 young) on Metal.

## Findings (2026-12-05)

- DXVK and DXMT share no code. DXVK is zlib; DXMT is LGPL 2.1 (CodeWeavers), so ours only as a
  fork. Each front end writes straight to its own backend: DXVK's records into its Vulkan core and
  turns DXBC into SPIR-V; DXMT's encodes Metal itself and turns DXBC into AIR through LLVM
  (`airconv`). One front end over both would be a third project following neither upstream.
- Mali support is DXVK's Vulkan side (driver gaps), not the Direct3D side, so it has nothing in
  common with DXMT; a shared front end would not help it.
- D3D9On12 (Microsoft, MIT) over DXMT's Direct3D 12 does not work as a whole (checked by
  `dxmt-mac`, 2026-12-05): it is a Direct3D 9 driver that Microsoft's closed `d3d9.dll` drives, not a
  `d3d9.dll`; it builds only with MSVC and pre-release WDK headers and pulls two closed DLLs
  (`DxbcSigner.dll`, `WinPixEventRuntime.dll`); DXMT's Direct3D 12 is off by default and incomplete.
  Its shader converter (shader models 1 to 3 into DXBC) and fixed-function emulation are reusable:
  `airconv` already reads DXBC.
- Apple silicon: the Mac runner is x86_64 Wine under Rosetta 2 (shown: The Big Catch: Tacklebox
  on DXMT at about 120 fps). There is no arm64 Mac build. One would need the game's x86 code
  emulated inside an arm64 Wine, the FEX path the Android plan already takes, so an arm64 Mac
  runner and Android would share Wine and FEX.

## FEX in place of Rosetta 2

The player, 2026-12-05 (Fedora): "we discussed if FEX should be added because Rosetta going away
/ Also we also need something like FEX for Android anyway since there is no rosetta there so maybe
/ One part that bugs me is that for some reason I don't have much faith in FEX that it'll be
performant enough but maybe it's just me".

- In an arm64 Wine, FEX runs as ARM64EC: Wine, DXVK or DXMT and the system DLLs run natively and
  only the game's own x86 code is translated, as Windows on Arm does with Prism.
- Rosetta 2 has Apple's hardware x86 memory ordering (TSO) and translates ahead of time; FEX on
  macOS or a phone pays for x86 ordering with barriers, so it should be slower on CPU-bound games.
- Settled by measurement, not belief: the same game's instructions and frames per logic tick
  (perf-units) under FEX and under Rosetta on the Mac, and under FEX on the test tablet, before
  the Mac runner changes.

## Proposal

- Keep one Direct3D backend per GPU API, each in its own fork: DXVK for Vulkan (Mali work there),
  DXMT for Metal.
- Direct3D 9 on the Mac is a front end of its own in our DXMT fork on DXMT's Metal core, as DXVK's
  sits on its Vulkan core: D3D9On12's shader converter and fixed-function emulation feed `airconv`'s
  DXBC path, and DXVK's Direct3D 9 (zlib) is the reference for the API's behaviour. No Direct3D 12
  in between and no closed DLLs.
- Share the runner across arm64 targets: Wine arm64 with FEX for Android and, later, the Mac.

## Direct3D 9 in DXMT: progress

- 2026-12-05, `dxmt-mac`: SomeoneIsWorking/dxmt branch `d3d9` (on 0df86108), behind meson option
  `enable_d3d9`. 4855fb3 is port-only (defaults and exports from DXVK ac01fcec, zlib, attributed);
  c7ff2a2 is the front end: device creation, Clear, Present, a vertex buffer and pre-transformed
  coloured triangles, read back exactly in 32- and 64-bit. No textures, index buffers, shaders,
  depth, render state, Reset or fullscreen yet; the fixed-function emulator and `airconv` are not
  wired in.
- 978574c: what Present shows checks out. The image read back from the front buffer
  (`GetFrontBufferData`) after Present matches the drawn triangle in 32- and 64-bit, with the DLL
  in the runner, and the window now closes cleanly. Runner `-3` does not ship it yet.
- It ships by replacing the runner's `lib/wine/<arch>-windows/d3d9.dll`: Wine passes over a builtin
  `d3d9.dll` beside the exe.
- The `DestroyWindow` hang (a view released twice on Cocoa's main thread, Direct3D 11 too) is fixed
  in our Wine fork 20952971.
