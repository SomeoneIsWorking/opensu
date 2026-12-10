---
id: 273
title: Zuma's Revenge calls the Mac too weak for Hi-Res mode
status: wontfix
created: 2026-12-09
updated: 2026-12-10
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

## Cause (2026-12-09, runner-mac through mac-rc)

The game's check (popcapgame1.exe 0x5bc280) accepts a card whose `System32\<Driver>` is dated 2002 or
later or whose description holds "nvidia", "radeon" or "ati ". Zuma asks Direct3D 8, which is Wine's
own d3d8 over wined3d on OpenGL, whose adapter reports "Apple M2", 1002:6810 and the driver
"aticfx32.dll", a file that is not there. So Test3D's warning is "Unsupported video card: Apple M2",
the game draws with software DirectDraw, and at each start it forces Hi-Res off unless 3D is
supported (0x47b931), which is the revert. Video memory is fine (512 MB, 92 wanted). DXMT 4d2243b
(in -8) names winemetal.dll as the driver for d3d9 and ddraw; the fix is a Direct3D 8 front end on
DXMT's d3d9, which runner-mac has started (a later runner release). Runner records:
geproton-mac docs/issues/zuma-hi-res-not-recommended.md.

2026-12-09, runner-mac through mac-rc: `GE-Proton11-12-macos-9` (geproton-mac ab9a621) carries
`d3d8.dll`, Direct3D 8 from DXVK's d3d8 (zlib) on DXMT's d3d9 (DXMT fd9dcc0, c1ee8ff, 043854c),
reporting winemetal.dll as its driver (4d2243b); the 32-bit DLLs build with SSE (efa11cc), so
Hi-Res loading under Rosetta drops from 285 s to 63 s. runner-mac saw Test3D's warning empty, the
Hi-Res title in 3D at 1280x720 and HiRes still 1 after a restart. Wine is as in -8, so the cursor
fix is in it. Open until the player sees Hi-Res stay on in openSU.

## Abandoned

The user, 2026-12-10, on Fedora (relayed by the fedora session): Mac work is abandoned.
Nothing further is done here.
