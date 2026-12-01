# Two-finger horizontal scrolling of the game list on a Mac's trackpad

Status: open.

Reported by the player (2026-12-01, Mac):

> Two finger horizontal touchpad scrolling wasn't working fine on macOS when scrolling the game
> list, should be inspected

Possibly related: SDL makes mouse events of a Mac trackpad's touches as of a touchscreen's, which
switched openSU to its touch layout ([the top bar](pointer-and-keys-top-bar-differ.md), fixed in
93d03f94); the trackpad's fingers may also reach the touch path while its scroll wheel events move
the grid.
