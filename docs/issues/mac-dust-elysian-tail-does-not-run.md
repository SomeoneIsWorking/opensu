---
id: 125
title: Dust: An Elysian Tail does not run on the Mac
status: wontfix
created: 2026-12-01
updated: 2026-12-04
---

# Dust: An Elysian Tail does not run on the Mac

Status: parked by the player (2026-12-04, Mac, relayed by `mac-rc`): Dust may stay broken for as long
as needed. Steam and .NET work through fumarole 82e5edc; Direct3D 9 is the only gap.

Reported by the player (2026-12-01, Mac):

> last time I used Mac I tried to play Dust: Elysian Tale but it couldn't run

Read from the Mac's logs (2026-12-01, through `mac-rc`): the Windows build installed by
fumarole, run with GE-Proton11-12-macos-x86_64 on 2026-11-28. Two faults, both fumarole's:

- The game's `steam_api.dll` asks for `SteamClient012`, which fumarole's `steamclient.dll` does
  not serve (fumarole `docs/issues/steamclient-old-interfaces.md`); the game exits with no window.
  Painted Wall took Wine's "Wine Mono Installer" window for the game's.
- The exit's cloud upload was refused (EResult 29) and every later launch stops on the same upload
  before Wine starts (fumarole `docs/issues/refused-cloud-upload-blocks-launch.md`).

Reported again by the player (2026-12-03, Mac), the toast "Dust: An Elysian Tail did not start":
this was expected to be fixed.

## Where it stands (2026-12-04, read on the Mac through `mac-rc`)

Both faults above are fixed in fumarole main (9fb7823 the refused upload; 003ecf3/addebff the
SDK 2012 interfaces), and Steam's redistributables put Microsoft .NET 4.0 and XNA 4.0 into
fumarole's prefix (0559558, 2f7de1c, 82e5edc). Fedora reaches Dust's title screen.

On the Mac (fumarole 82e5edc, GE-Proton11-12-macos-x86_64) two runs each end about 20 s in with
Wine exit 6: wined3d's legacy OpenGL path logs "GL_INVALID_ENUM from Querying context profile"
(`adapter_gl.c` 3437), "creating VAO" (`context_gl.c` 2157), glClear, and twice
"wined3d_swapchain_resize_buffers Something's still holding back buffer 0"; then an unhandled CLR
exception 0xe0434352 in the WinForms message loop, with d3d9, d3dx9_41 and wined3d loaded. No
crash log from the game.

## Cause

Dust is XNA 4 HiDef on Direct3D 9. On the Mac runner Direct3D 9 goes through wined3d on a legacy
OpenGL context, which fails here; DXMT covers only Direct3D 10/11.

## Fix

A Direct3D 9 path that does not use macOS OpenGL ([dxmt plan](../plans/dxmt.md) step 2). The runner
already has Vulkan (MoltenVK 1.4.2, `--with-vulkan`), so first wined3d's own Vulkan renderer
(`WINE_D3D_CONFIG=renderer=vulkan`), then DXVK's `d3d9` on MoltenVK if that fails.

Tried 2026-12-04: wined3d's Vulkan renderer has no Direct3D 9 shader path ("Failed to compile
shader, ret -5"); DXVK-macOS was dropped by the player ("I don't trust these things"); DXMT has no
Direct3D 9. Nothing is built for Dust until the player asks.
