---
id: 254
title: Zuma's Revenge shows only a white screen on the Mac
status: open
created: 2026-12-08
updated: 2026-12-08
---

# Zuma's Revenge shows only a white screen on the Mac

The player, 2026-12-08 (MacBook Air): Zuma's Revenge shows only a white screen on the Mac

Zuma's Revenge (Steam 3620) starts through fumarole on GE-Proton11-12-macos-x86_64 since its
-changedir fix (fumarole 3d9f7d1) and stays white. It is a Direct3D 9 game, drawn by wined3d on
OpenGL; DXMT covers only Direct3D 10 and 11.

From the Mac agent's launch log (paintedwall-87176-game-1.log), counted:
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
