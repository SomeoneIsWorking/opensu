---
id: 272
title: /frame.png on the Mac leaves out an embedded game
status: wontfix
created: 2026-12-09
updated: 2026-12-10
---

# /frame.png on the Mac leaves out an embedded game

Found by mac-rc, 2026-12-09 (MacBook Air), with Zuma's Revenge embedded in openSU 2a8ddbb6: `GET
/frame.png` renders only openSU's own layer, so it comes back black (white on the first grab) while
the game shows in the window. A tool reading the frame cannot see the game.

Owner: `src/app/game_overlay_layer_host.mm` hosts the game's windows as `CALayerHost` views under
SDL's Metal view; the frame probe reads the shell's render target, which never holds them. Either
the probe composites the hosted layers, or its answer says the game layer is not in it. Not
reproduced on HEAD yet; it needs the Mac.

## Abandoned

The user, 2026-12-10, on Fedora (relayed by the fedora session): Mac work is abandoned.
Nothing further is done here.
