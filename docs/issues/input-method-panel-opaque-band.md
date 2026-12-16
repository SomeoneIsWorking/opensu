---
id: 315
title: The input method's panel paints an opaque black band over the desktop above the keyboard
status: resolved
symptom: with openSU's keyboard shown on the Plasma desktop, a black band about 215 px tall covers the full width of the screen above the keyboard card
state_items: []
tags: [keyboard, input-method, wayland]
created: 2026-12-16
updated: 2026-12-16
---

# The input method's panel paints an opaque black band over the desktop above the keyboard

Found 2026-12-16 by the opensu-os agent on the ROG Ally (1920x1080, Plasma desktop, image
`7a06e8e1`, `opensu-input-method` from openSU's install in `~/.local/bin`). KWin's
`forceActivate` showed openSU's keyboard. The keyboard card is drawn at the bottom centre, about
800x140 px. Above and beside it, the whole panel surface is opaque black from about y 790 down to
the taskbar, the full 1920 px width, hiding the desktop.

Expected: only the keyboard card covers the desktop. The rest of the panel is transparent, or the
panel is no larger than the card.

Screenshot: opensu-os `scratch/ally-checks/osk3.png` on the Fedora PC (not committed).

Cause: the panel clears to transparent (`KeyboardPanel::paint`), but its window was opaque on
Wayland. SDL's Vulkan swapchain asks for opaque composite alpha unless the window has
`SDL_WINDOW_TRANSPARENT`, so Mesa gives KWin a buffer without alpha, and SDL marks the surface
opaque. `SDL_ClaimWindowForGPUDevice` refused transparent windows (upstream too, for D3D12), and
gpu2d's only Linux transparency was X11's ARGB visual.

Fix:
- The SDL fork (`7b86d2a8`) lets a Vulkan device claim a transparent window.
- gpu2d (`16ddefe3`) opens a Wayland window transparent, and opens it again opaque where the SDL
  in use refuses the claim; `GpuWindow::translucent` says which.
- openSU pins both, and the panel logs which window it got.
- opensu-os builds `opensu-input-method` against the fork.

Shown in the opensu-os image (nested KWin 1920x1080): the log reads "the panel's window is
translucent". With Fedora's SDL forced in, it reads "opaque". gpu2d's `window_wayland_test` passes
both ways.

Shown on the Ally's desktop (2026-12-16 03:03, opensu-os image `3caabb13`, a forced show over the
desktop): the panel is a rounded card at the screen's foot with the wallpaper around it, no black band.
