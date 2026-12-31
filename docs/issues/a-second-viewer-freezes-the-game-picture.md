---
id: 673
title: A second viewer on the game's stage freezes its picture for good
status: open
symptom: after another program read a stage's PipeWire node for a few seconds, the running game's picture stayed frozen until the game was closed
state_items: []
tags: [stage, pipewire, gamescope]
created: 2026-12-31
updated: 2026-12-31
---

# A second viewer on the game's stage freezes its picture for good

Reported 2026-12-31 from the Ally, openSU 0.7.2-1323-gcb92681fb, during Toy Story 2: an agent attached `gst-launch pipewiresrc` to both Gamescope
nodes for about 6 s. From then on `gamescope-stage.log` repeated "pipewire: warning: out of buffers", and the picture stood still until
the game was closed 3 minutes later. Asked for: a second viewer costs a moment at most, and frames of a running game can be saved without
attaching to the node.

Known: Gamescope has one output port whose buffers every link shares ([246](capture-stuck-at-first-window-size.md)). `request_buffer` in the
fork's `src/pipewire.cpp` found none to dequeue, so buffers did not come back after the second link left. Why not is not known.

Next: a headless Gamescope with a test pattern, `StageLink` on it and a second consumer that comes and goes, away from the player's machines while
they play. The stream's owner, Gamescope, is where running out for good can be told from a still game; `StageLink` cannot tell them apart.
