---
id: 529
title: Hades fills the tablet's memory while it loads, and Android ends it
status: investigating
symptom: Hades on the tablet closes 25 s after Play, or openSU with it; lowmemorykiller in the log
state_items: [S077]
tags: [android, wine, dxvk, memory]
created: 2026-12-24
updated: 2026-12-24
---

# Hades fills the tablet's memory while it loads, and Android ends it

Found on the MatePad (12 GB) on 2026-12-24: in one of three starts Android ended the game and openSU in the foreground.
The game's own process holds 1.3 GB; DXVK had 6.8 GB allocated and 6.3 GB in use (`dxvk.hud = memory,allocations`).

Cause: Hades' art is BC7 (format 28 in its packages), and the Maleoon 910 cannot sample BC7: random blocks read back as
garbage. DXVK unpacks it to RGBA8 on upload, four times its size. An earlier note here took the art for BC3.

What helps only BC1 to BC3 games: the chip samples those three as they are although its driver reports none, and the DXVK
fork uses them directly (`DxvkAdapter::getUnreportedFormatPeer`, Wine for Android 11.22-2). Hades still died with it on
2026-12-24 at 21:04: free memory went from 6 GB to 0.7 GB in ten seconds, and lowmemorykiller ended the game. openSU itself
lived on.

Next: DXVK repacks BC7 into ASTC 4x4 on upload, which has the same size per block and which the chip samples.
