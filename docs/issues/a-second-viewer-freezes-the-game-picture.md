---
id: 673
title: A second viewer on the game's stage freezes its picture for good
status: resolved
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

## Cause

`src/pipewire.cpp:request_buffer` of the Gamescope fork. PipeWire counts a buffer's viewers in metadata every process shares, and gives the buffer
back only at zero. A viewer that hangs or is killed never counts down. The stream has 4 buffers: each lost one costs the others pictures, and with all
4 lost there are none until every link is gone. Why that viewer hung on the Ally was not seen; `gst-launch-1.0` asking for NV12 hangs so every time.

## Fix

Fork `baabe4a7`: when the stream finds no free buffer, it takes back those held longer than 250 ms, and at once while a viewer keeps collecting them.

`tools/stage_viewers.py` attaches viewers that ask for another format, leave, are killed or hang beside one that stays. Before, the first froze the
picture for good. Now the staying viewer keeps 60 pictures a second beside and after each.

## Saving frames

`pipewiresrc` on the node is safe with this Gamescope, which a game started before the update does not have. openSU's own `POST /record` writes the
frames its window shows, without a second viewer.
