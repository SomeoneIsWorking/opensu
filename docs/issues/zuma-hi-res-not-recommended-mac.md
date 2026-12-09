---
id: 273
title: Zuma's Revenge calls the Mac too weak for Hi-Res mode
status: open
created: 2026-12-09
updated: 2026-12-09
---

# Zuma's Revenge calls the Mac too weak for Hi-Res mode

The player, 2026-12-09 (MacBook Air, Zuma's Revenge in openSU on runner GE-Proton11-12-macos-7), a
screenshot of the game's options with: "Hi-Res mode is not recommended for your machine, and could
cause problems. This will also require a restart. Your progress will be saved. Do you wish to enable
it anyway?"

An Apple silicon Mac is far past what the 2009 game asks for, so the game is reading a weak machine
from what the runner reports. The game draws DirectDraw 7 through the dxwrapper fork's Dd7to9 over
DXMT's Direct3D 9 (geproton-mac `docs/plans/d3d9-metal.md`). PopCap's framework judges the machine
from its 3D test and from the video memory and caps DirectDraw and Direct3D report; the reading here
is not yet traced. Owner: the Mac runner (runner-mac, through mac-rc); openSU only launches the game.

The player, 2026-12-09 (MacBook Air): it does not work; the setting reverted by itself. Enabling Hi-Res
anyway does not stick: the game goes back to its lower mode by itself.
