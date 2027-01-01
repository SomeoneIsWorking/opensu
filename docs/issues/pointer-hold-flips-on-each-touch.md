---
id: 191
title: The window lets go of the pointer and holds it again on every finger event
status: wontfix
created: 2026-12-03
updated: 2026-12-06
---

# The window lets go of the pointer and holds it again on every finger event

Found 2026-12-03 (ROG Ally) tracing `issues/edge-guide-tap-over-hosted-game.md`.

## Status

Open.

## Observed

Tomba! on the stage (it hides its cursor, so the window holds the pointer): each injected finger
event logs `[shell] pointer let go` and, about 1 ms later, `[shell] pointer held`, and the frames
between the finger's events read as the mouse's (`PointerFrame::touch` false).

## Expected

A finger on the screen leaves the hold off until the mouse moves again; the hold does not flip per
event.

The player, 2026-12-06: not seen in play; work on something else. Parked until it shows in play.

## Suspected cause (not reproduced)

`src/app/shell_window.cpp:ShellWindow::handle` counts every mouse motion that is not
`SDL_TOUCH_MOUSEID` as the mouse taking over. Letting the hold go
(`SDL_SetWindowRelativeMouseMode(false)`) warps the pointer back (SDL `SDL_mouse.c`), and on Wayland
`Wayland_SeatWarpMouse` reports motion with the seat's mouse id and no movement, which clears
`pointerTouch_` so the next pass holds again.

2026-12-06 on the Ally the hold never engaged on Tomba!'s title screen (no "pointer held" or "let go"
at all), so the flip did not show.

## Next

Reproduce where the hold engages, logging `which`, `xrel` and `yrel` for each motion. If the motion
that flips it has zero movement, a non-touch motion that does not move leaves `pointerTouch_` as it is.

2027-01-01: issue 681 passes touches on to the window in the login session, and `PointerLead` ignores a mouse motion of
nothing, which covers the cause suspected here.
