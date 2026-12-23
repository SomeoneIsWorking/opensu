---
id: 509
title: One tool says what a change does to a game's speed
status: in-progress
created: 2026-12-23
---

# One tool says what a change does to a game's speed

Asked for by the user on 2026-12-23, during the work on I Am Fish (499): measuring needs a tool whose answer can be
relied on. Until then each result came from frame rates of separate runs, which heat, the power limit, boost after a
change and other jobs moved by more than the change did.

## What it answers

"Change B against A: this much less graphics work a frame, in these passes, this sure", or "no difference that can be
told apart from chance". It never gives one frame rate as proof.

## Design

- **A Vulkan layer** times every pass and compute shader of the normally running game on the graphics chip. It works for
  any game on Vulkan, DXVK and vkd3d included, on this PC and on the Ally, and is in place for the measured run only.
- **Units that other load does not move:** each pass's time together with the chip's clock in that moment, so also its
  clock cycles; draws, triangles and shaded pixels, which are the same on every run. Frame rate, power and temperature
  stand beside them as context.
- **A and B in one run wherever the change allows it:** the layer switches between them every few frames (a shader
  replaced or left out, a pass at another size), so both see the same heat, clock and scene. A change in the game's
  files needs two runs: they alternate A, B, B, A, at the same spot.
- **The answer has its uncertainty:** the difference of each pass and of the frame with its spread over the batches; a
  difference inside the spread is reported as none. A run is refused when another job uses the graphics chip, or when
  its clock or temperature had not settled.
- **Names:** Unity's compute shaders are named from the game's files, passes by their targets' size and formats.
- **A picture of A and of B** from the same moment, with their difference, so that a saving that costs looks is seen.
- One command, usable by every agent that works on a game's speed.

## Steps

1. The layer and its report as a tracked tool, from `scratch/passtime`, with tests of the report on recorded tables.
2. Compare two runs with the spread; check that A against A says "no difference" and that a known extra cost is found.
3. Switching inside one run.
4. The run on the Ally as one step: reserve, start muted, reach the spot, measure, put everything back.
5. I Am Fish's fog with 48 slices against 113 is its first real question (499).
