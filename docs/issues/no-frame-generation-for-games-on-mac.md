---
id: 590
title: Games played on the Mac have no frame generation
status: open
symptom: frame generation is missing from the settings of a game on the Mac
state_items: []
tags: [macos, framegen]
created: 2026-12-27
updated: 2026-12-27
---

# Games played on the Mac have no frame generation

Noticed 2026-12-27 on the Mac (M2 MacBook Air) while playing Zuma's Revenge.

On Linux the Gamescope fork makes the frames, and the Mac has no Gamescope. A Wine game's Metal layer goes from DXMT to openSU's window
without openSU reading its pictures, so the generator's place would be DXMT's present. The generator is Vulkan compute, which the Mac runs
only through MoltenVK. The guest's side of the same gap is step 7 of [remote-frame-generation](../plans/remote-frame-generation.md).

Asked 2026-12-27 on the Mac: whether Gamescope itself can be ported. As a compositor it has no use here: it stands on Linux's DRM, DMA-BUFs, Wayland
and Xwayland, and a Mac game's picture passes through none of them. What carries over is its generator, the fork's `framegen/` library, which already
builds without Gamescope and needs only a Vulkan device.
