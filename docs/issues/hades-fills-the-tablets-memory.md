---
id: 529
title: Hades fills the tablet's memory while it loads, and Android ends it
status: investigating
symptom: Hades on the tablet closes 25 s after Play, or openSU with it; lowmemorykiller in the log
state_items: [S077]
tags: [android, wine, dxvk, memory]
created: 2026-12-24
updated: 2026-12-25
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

Fixed in the DXVK fork (`android`, db6f5807 to db3f186b; wine-android d701c84), built, not in a published Wine for Android
yet: BC7 is encoded to ASTC 4x4 on upload, the same size per block and a format the chip samples. On the tablet on
2026-12-25 Hades reached its menu about 35 s after the first loading picture and stayed there; available memory went from
7.6 GB to 3.5 GB and held, where it fell to 0.8 GB before and Android ended the game. Against the BC7 decode the textures
are at 46.3 dB over 150 of Hades' own (worst 38.9).

Left: Wine for Android 11.22-3 with it, then memory and frame rate in a room.

The ASTC change is published in Wine for Android 11.22-3 (2026-12-25). Left: memory and frame rate in a room.

On 2026-12-25 with Wine for Android 11.22-5 and openSU 0.7.2-925 the Direct3D build reached its menu: available memory went from
6.6 GB to 2.7 GB and held for the 40 s watched. Not measured in a room.
