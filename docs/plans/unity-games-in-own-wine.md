---
id: 499
title: Unity games run faster in openSU's own Wine
status: planned
created: 2026-12-23
---

# Unity games run faster in openSU's own Wine

A maybe of the user's, 2026-12-23: make Unity games in general lighter in openSU's own Wine. It covers the whole layer
between the game and the chip, so DXVK and the graphics driver as well.

## Known

- I Am Fish (Unity 2020.3, D3D11) on the Ally at 15 W, under Proton Experimental with fsync, is held back by the
  graphics chip: 4 processor threads instead of 16 gave 29 fps for 28. Wine has little to win there.
- Its 15 job threads wake about 60,000 times a second and use about two cores at 1.4 GHz. On a chip whose power is
  shared, power the processor does not use can go to the graphics.
- The Ally's kernel has ntsync as a module (`CONFIG_NTSYNC=m`), and nothing loads it, so no `/dev/ntsync`.

## Steps, each kept only if it measures better

1. ntsync loaded by openSU OS. The Wine picks it up by itself.
2. One Unity game the processor holds back, chosen by measuring: frame time, processor time and power with openSU's
   Wine and with Proton Experimental, each with fsync and with ntsync.
3. Fewer job threads for Unity games on a handheld (`-job-worker-count`), at a fixed power limit. As an option of the
   game's first; for all Unity games only if none measured gets worse.
4. DXVK and the driver, where I Am Fish is held back. A graphics capture lists its costliest passes first. Then, each
   against the same scene at the same power limit: other DXVK and Mesa versions, a cheaper version of one pass or
   shader for that game, and `RADV_FORCE_VRS`, which costs sharpness.
