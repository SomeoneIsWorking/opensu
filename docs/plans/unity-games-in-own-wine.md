---
id: 499
title: Unity games run faster in openSU's own Wine
status: dropped
created: 2026-12-23
---

# Unity games run faster in openSU's own Wine

Dropped 2026-12-29: no more work on I Am Fish's speed. It comes off the Ally with its saves kept, and is streamed from
the PC instead. What was learned stays below.

A maybe of the user's, 2026-12-23: make Unity games in general lighter in openSU's own Wine. It covers the whole layer
between the game and the chip, so DXVK and the graphics driver as well.

2026-12-23, after repeated reports about power profiles: the aim is I Am Fish made cheaper to draw. Which profile or
setting gives more frames is not an answer to it.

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
5. Unity's own detail level (`QualitySettings.lodBias`) lowered for a game that never sets it, as I Am Fish does not. Tried
   on a copy of that game first.

## What a frame of I Am Fish holds

Level 3, 1920x1080, High, one RenderDoc capture on 2026-12-23: 6.2 million triangles. It is heavy with geometry, so one
cheaper shader (step 4) promises little. Draws are not timed: RenderDoc inflates thousands of small ones.

| Pass | Draws | Million triangles |
| --- | --- | --- |
| Solid objects | 2184 | 3.2 |
| Sun shadows, 2 cascades, 3072x1536 | 1170 | 1.8 |
| Depth prepass | 328 | 0.5 |
| Second depth and motion pass | 66 | 0.3 |
| Water and other transparent surfaces | 53 | 0.2 |

### What each part costs

Timed with a Vulkan layer on the normally running frame (2026-12-23, this PC's RX 6700 XT, proportions only, about 9.3 ms of
work a frame; the Ally still has to be timed). The compute shaders are named from the game's own files.

| Part | ms |
| --- | --- |
| Solid objects | 1.67 |
| Volumetric fog: lighting 1.20, voxels 0.16, filter 0.17 | 1.53 |
| Transparent surfaces and other passes on one colour target | 1.28 |
| Sun shadows | 0.87 |
| Second depth and motion pass | 0.83 |
| Lighting of the solid objects (three kinds of tile) | 0.73 |
| Depth prepass | 0.48 |

- 0.74 of the 2.9 million triangles of solid objects survive culling, and 3 million pixels are shaded, so there is little
  overdraw.
- The fog's lighting is the dearest single shader. Lighting its volume every second frame, or half of it in turn, is the
  first candidate for a cheaper pass that looks the same.

On the Ally (2026-12-24, `tools/frame_cost`, 15 W, 1920x1080): the fog at 48 slices against the game's 113 makes the frame
2.6 ms cheaper (5.7 %, give or take 1.4 ms): its lighting 6.4 to 3.2 ms, its filter 1.0 to 0.5 ms. What it changes in the picture still has to be
compared at one moment.

Unity's detail level at half (step 5) is undecided there, at most a small gain: its one start on 2026-12-24 took 47.3 ms,
within the 46.4 to 47.9 of the game's own starts. It drew 5.39 against 5.60 million triangles, too few to be worth more
starts; most of the level's models have no simpler version.

## Cheaper shaders in DXVK (step 4)

2026-12-25: openSU's own Wine has a DXVK whose shader compiler skips texture reads that would be multiplied by zero
(wine-opensu, its plan 2). It is no rule for one game: 301 of I Am Fish's 8926 shaders have such reads. Replayed on the
Ally's chip with the shaders that Wine's DXVK makes, the picture is the same byte for byte:

| Pass | Change |
| --- | --- |
| Fog lighting | 0.9 to 1.0 ms less, 22 % |
| Water, one full-screen draw | 0.04 ms more, 1 % |

On this PC's RX 6700 XT the fog lighting goes from 0.650 to 0.491 ms, 24.5 %.

The game reaches its underwater menu with it, and looks right (Fedora, hidden). It comes to players when a release of that
Wine does (375). Still to measure: a whole frame of Level 3 on the Ally.

The water is, after the fog's lighting, the dearest single shader replayed: 0.5 ms on this PC, 3.6 ms on the Ally. Moving constant loads out of
the fog's loops saved 6 % more, but made the driver keep four times as many values in memory, so it was left out; groups
of 32 threads gained nothing.
