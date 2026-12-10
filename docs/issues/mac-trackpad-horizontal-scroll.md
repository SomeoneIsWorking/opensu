---
id: 122
title: Two-finger horizontal scrolling of the game list on a Mac's trackpad
status: wontfix
created: 2026-12-01
updated: 2026-12-10
---

# Two-finger horizontal scrolling of the game list on a Mac's trackpad

Status: fixed here; the Mac check is open.

Reported by the player (2026-12-01, Mac):

> Two finger horizontal touchpad scrolling wasn't working fine on macOS when scrolling the game
> list, should be inspected

Possibly related: SDL makes mouse events of a Mac trackpad's touches as of a touchscreen's, which
switched openSU to its touch layout ([the top bar](pointer-and-keys-top-bar-differ.md), fixed in
93d03f94); the trackpad's fingers may also reach the touch path while its scroll wheel events move
the grid.

Cause: two owners. `ShellWindow` dropped SDL's sideways wheel (`event.wheel.x`), and gpu2d's
`CellGrid::wheel` stepped a whole column for every wheel event, where a trackpad sends many
fractions of a notch. Now the sideways wheel counts like the vertical one (right is on), and the
Navigator holds a screen's fractions (`ViewState::wheelCarry`) and hands the grid whole notches
(gpu2d 9347d0e). Shown in a hidden run with `/pointer "wheel 640 300 -0.1"` ten times: one column,
not ten; `wheel 640 300 0 0.25` eight times: two columns.

## Abandoned

The user, 2026-12-10, on Fedora (relayed by the fedora session): Mac work is abandoned.
Nothing further is done here.
