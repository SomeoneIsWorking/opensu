# Direct3D on the Mac through DXMT

Status: planned.

Asked by the player (2026-12-01, Mac):

> I want to also start the work on DXMT, I think we can make one thing that is DXMT+DXVK
> although not necessary, I installed Xcode on Mac and there is a mac-rc agent you can talk to.

What it is: Windows games on macOS run through openSU's Wine runner; DXMT translates Direct3D
10/11 to Metal directly, where DXVK goes through Vulkan and MoltenVK. The "one thing" is a single
Direct3D layer openSU ships as a download (never bundled), DXMT where it covers the game and DXVK
where it does not; one combined build is optional.

Work runs on the Mac through the `mac-rc` session; Xcode is installed there.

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

## Steps

1. **Facts on the Mac.** Where the GE-Proton11-12-macos-x86_64 runner came from and what draws
   D3D in it now (wined3d on OpenGL, or DXVK on MoltenVK), which installed Windows games use
   D3D10/11, and whether DXMT v0.80's release DLLs load in that Wine (11.0 staging).
2. **One game by hand.** DXMT's release put into a copy of the runner, a D3D11 game run, its
   frames and commit-to-glass compared against the same game on the current path.
3. **Our fork, built.** `SomeoneIsWorking/dxmt` forked, built against the runner's Wine on the Mac
   (LLVM 15 provisioned under `~/dev`), packaged by a tag-started workflow; the one package holds
   DXMT for D3D10/11 and DXVK for what DXMT does not cover, if that proves worth it.
4. **openSU downloads it.** `WineRunners` fetches the package by checksum with the Mac runner,
   puts the DLLs in place, and a launch on the Mac sets the overrides; a Downloads row like the
   runner's.
