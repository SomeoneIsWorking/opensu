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

The user added the same day that it has to find hot spots as well as compare versions, as one reliable tool made with care,
and that it comes before the work that depends on it.

## What it answers

"Where does the time go": first what limits the frame (the graphics chip, the processor, or waiting for a power limit, a
frame cap or a stream), then the costs ranked by their share of the frame, passes and shaders on the graphics side,
threads and functions on the processor's, and how much of the frame the list explains.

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

- **The processor's side** is perf-units' `perf_run.py` and `perf_compare.py`, extended there, not written again. For a
  game under Wine, functions are named as far as symbols allow and the unnamed share is stated.
- **The measured spot is proven** before and after: the level by its draws and memory, nothing lying over the game. Draws
  and triangles move with the scene's clouds, leaves and people, so they have a spread too.
- **Pairs are compared at a like clock.** Memory does not follow the chip's clock, so a pass's cycles are not free of it;
  both clocks are logged and a pair that differs too much is refused.
- **The tool's own cost** is measured by leaving the passes untimed in every other batch.
- **A run always cleans up**, a failed one too: files by hash, saves compared, power profile, sound. It says beforehand how
  many starts of the game a question takes.
- Changes that could cost looks are seen at more than one spot and in a short moving stretch.

## Steps

1. The layer and its report as a tracked tool, from `scratch/passtime`, with tests of the report on recorded tables.
2. Compare two runs with the spread; check that A against A says "no difference" and that a known extra cost is found. A
   slowdown put in on purpose comes out at the top, blamed on the right pass or function, once on each side.
3. Switching inside one run.
4. The run on the Ally as one step: reserve, start muted, reach the spot, measure, put everything back.
5. I Am Fish's fog with 48 slices against 113 is its first real question (499).
6. The lighter models of the same level, with their triangle count.
7. Once proven it moves to re-harness for every game project and `perf-units` names it. Whether the layer loads on Android
   is noted; it does not hold up the first version.

## Progress

- 2026-12-23: steps 1 to 3 are done for the graphics side and for finding the limiting thread
  (`tools/frame_cost`, `docs/design/frame-cost.md` with the proof on a test game).
- 2026-12-24: step 4 is written and has run on the Ally as far as I Am Fish's menus, cleaning up after itself each time
  (`tools/frame_cost/device.py`); the layer saves the game's own picture; Unity's shaders get their names; functions on
  the processor's side come from `perf_run.py --functions` in re-harness.
- 2026-12-24: keys and clicks go to the game's own X display, which reaches the level there.
- 2026-12-24: step 4 is done: I Am Fish's Level 3 measured on the Ally, 35.8 ms a frame, the graphics chip its limit,
  94 % of it named. In step 5 the tool refused a fog comparison whose last start ran at 15 W on a device builds had
  warmed; every start now waits for the chip to cool, and a line the game is still
  writing is left for the next look.
- 2026-12-24: runs at one spot lay 36 and 44 ms apart, those in the chip's boost at 19 W and those after it at 15 W. `settle`
  now waits the boost out; two starts of the same files after it came to 44.39 and 44.36 ms.
- 2026-12-24: step 5 is done. At 15 W, two starts with 48 fog slices against four of the game's own 113 take 2.6 ms less
  graphics work a frame (5.7 %, give or take 1.4 ms), in the fog's lighting and its filter. Two starts of each had given
  0.8 for the uncertainty, as those two originals lay close together.
- 2026-12-24: step 6 is done: half the detail distance draws 4 % fewer triangles; its single start lies within the spread of
  the originals, so any gain is small and undecided (499).
- 2026-12-24: step 7 is done: the layer, the hot spots, the comparison and Unity's names are re-harness' `frame_cost.py`
  (its `docs/frame-cost.md`), and `perf-units` says when to use it. `tools/frame_cost` here keeps the run on an openSU
  device. On the kept runs of step 5 the moved tool prints the same as before.
- 2026-12-24: Android, from its documentation only: a layer loads there when it is enabled by name in a debuggable app or
  one that allows injected layers; there are no implicit layers. This layer would need an Android build with other exports
  and another way to its settings (re-harness `docs/frame-cost.md`, Android).
- 2026-12-24: a reservation of the device ends with the program that asked for it, also while it still waits for its
  turn; one had been left in the Ally's queue.
- Open: pictures of A and B from one moment.
- 2026-12-25: a pass of a recorded frame is replayed without the game, with a changed shader, group size or number. Four
  passes of I Am Fish, 98 to 288 MB each, came out of a 3.1 GB capture in under a minute and a half with 0.2 GB of main
  memory in use (the contents go to the graphics card), and replayed on the Ally's chip in under 310 MB: fog, water and 53
  draws of solid objects. Depth, motion and the fog's light equal the recording byte for byte, colours within 0.00 %. A
  replay says no when graphics memory is not free. The capture itself is deleted.
- The replay's times are for A against B: the fog's lighting took 0.651 ms on the recording's own card, each time within 0.001 ms.
  RenderDoc's times of the same dispatch lie between 0.95 and 3.29 ms, most likely with its clock, and in cycles a pass costs
  somewhat more in the running game, where other work can overlap it (re-harness `docs/frame-cost.md`).

2026-12-24: `--b` takes a folder laid out as the game's data folder, and files the game does not have are added and taken
away again; `frame_cost.py compare --fewer-draws` judges a change that leaves draws out. Not yet run on a device with
added files. On the tablet the tool found what kept Hades slow (wine-android, plan 0020).
