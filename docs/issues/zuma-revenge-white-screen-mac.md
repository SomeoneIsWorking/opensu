---
id: 254
title: Zuma's Revenge shows only a white screen on the Mac
status: fixed
created: 2026-12-08
updated: 2026-12-09
---

# Zuma's Revenge shows only a white screen on the Mac

The player, 2026-12-08 (MacBook Air): Zuma's Revenge shows only a white screen on the Mac

Zuma's Revenge (Steam 3620) starts through fumarole on GE-Proton11-12-macos-x86_64 since its
-changedir fix (fumarole 3d9f7d1) and stays white. It draws through DirectDraw 7 / Direct3D 7
(wined3d on OpenGL on this runner); DXMT covers only Direct3D 10 and 11.

From the Mac agent's launch log (opensu-87176-game-1.log), counted:
- 12x `err:opengl:fs_hack_setup_gamma_shader Compiling gamma vertex shader failed: ERROR: 0:1: '' :
  version '330' is not supported`
- 12x GL_INVALID_ENUM from "Querying context profile" (adapter_gl.c:3437) and from "Reading back the
  PBO test texture" (adapter_gl.c:513)
- 29x GL_INVALID_ENUM from creating a VAO (context_gl.c:2157), 29x from glClear, 9x from
  glActiveTexture

The Mac agent's reading, not yet checked: Proton's fullscreen hack draws the game through a GLSL 330
gamma shader, and macOS gives a 2.1 legacy context unless a 3.2 core profile is asked for, so the
shader fails and its output never reaches the window. Owner: the Mac runner (dxmt-mac).

The player, 2026-12-08 (MacBook Air): OpenGL is not wanted

So the fix is not the fullscreen hack on OpenGL, but Direct3D 9 on Metal with no OpenGL in the path:
first wined3d's Vulkan renderer over the runner's MoltenVK, then, if that falls short, Direct3D 9 in
our DXMT fork. Owner: runner-mac (`~/repo/geproton-mac` on the Mac), which took over the macOS runner
from dxmt-mac.

## Cause (runner-mac, 2026-12-08)

The game never presents a frame. PopCap's start-up 3D test fails ("Alpha blend Not Supported", kept
in `HKCU\Software\SteamPopCap\ZumasRevenge\Test3D`), and the game then loops on setting up 2D
DirectDraw. The player's OpenGL logs show the same. The GLSL 330 gamma shader above is not the
cause.

The player, 2026-12-08 (MacBook Air), after why Vulkan rather than Metal: "Add
metal please". Then: game windows should ideally be windowed and resizable so the
Mac's own full-screen mode can be used, though this does not matter when launched from
openSU, and on a game asking for full screen: "Well it can mimic what the green button does if game
requests fullscreen, I don't think it's mandatory though".

Plan (geproton-mac `docs/plans/d3d9-metal.md`, 280a70e): the game's `ddraw.dll` is a
SomeoneIsWorking fork of dxwrapper's Dd7to9 (zlib), over a native `d3d9.dll` in our DXMT fork
(branch d3d9), then winemetal and Metal: no OpenGL and no Vulkan. Games get resizable windows.
Records in geproton-mac 66b58fd, 4c0d258 and bb43879. openSU and fumarole need no change.

Progress 2026-12-08, reported by runner-mac through mac-rc and not yet seen by the player: on a
runner build that has not been released, the game reaches its "Click to continue" title screen,
drawn on Metal with no OpenGL or Vulkan (runner-mac's probe frame at present 1260).
- Path: DirectDraw → dxwrapper fork 6f13cad → DXMT d3d9 741bd4b → Metal; runner geproton-mac 36e1951.
- The dxwrapper fork fills in the DirectDraw exports that upstream's Dd7to9 left null, which had
  made Zuma jump to 0.
- PopCap's Test3D passes, and there is no "Unsupported video card" warning.

Still to come before the runner release:
- pixel and vertex shaders (milestone 4);
- a 33 px menu-bar offset, which shows as a black band at the top (milestone 5).

Later on 2026-12-08 (runner-mac, relayed by mac-rc): the title screen comes up full 800x600 through
DXMT's own ddraw, with no dxwrapper; runner-mac is taking dxwrapper out of the runner, so the path is
the game, DXMT's ddraw, DXMT's d3d9, Metal. Not yet in a runner release.

The issue stays open until the release reaches the player, who still sees white on the current
runner.

The player, 2026-12-09 (Mac), relayed by mac-rc: make Zuma work in openSU here, with openSU
downloading and using the correct runner. Earlier, relayed the same day: Zuma's Revenge did not seem to work
in openSU yet. The Air was still on the 5 December runner, since openSU never updates a Mac runner
(`library/ge_proton`'s `publishedHere` is false on macOS). mac-rc installed release
GE-Proton11-12-macos-5 by hand, and on it the game reaches its title screen in runner-mac's probe
frames. The fix is for openSU to follow `SomeoneIsWorking/geproton-mac`'s runner releases itself.

2026-12-09, mac-rc: launched through openSU (`/game/launch steam:3620`) on the hand-installed
GE-Proton11-12-macos-5, the game shows a window 13 s in and DXMT's probe frame 2000 is the title
screen. openSU now fetches that runner itself on macOS (`library/ge_proton`, a15e947e); not yet run
on the Air, and the player has not seen the game in openSU yet.

2026-12-09, mac-rc, regression from the rename back to `opensu` (9a31022f): on openSU a15e947e with
runner -6 the game exits 0 after 52 s and openSU logs "closed before it showed a window". openSU now
sets `OPENSU_EMBED_SOCKET` and the runner's winemac waits on `PAINTEDWALL_EMBED_SOCKET`. runner-mac
is asked for a `-7` that reads the new name; until it is on the Air, Windows games do not run in
openSU there.

2026-12-09, mac-rc: with runner `GE-Proton11-12-macos-7` (winemac reads `OPENSU_EMBED_SOCKET`,
installed by hand since geproton-mac is private) and openSU 2a8ddbb6 in /Applications, the game runs
embedded: "[wine] Zuma's Revenge runs under GE-Proton11-12-macos-7 through fumarole", "[embed] the
game is shown inside openSU's window", and DXMT's dump at present 900 is the title screen. The
rename regression is over. Open until the player sees it in openSU.

2026-12-09: the player plays it in openSU on the Air on runner -7 (mac-rc saw the session) and sent
a screenshot from inside the game's options, so the white screen is fixed. The Hi-Res warning in
that screenshot is issues/zuma-hi-res-not-recommended-mac.md.
