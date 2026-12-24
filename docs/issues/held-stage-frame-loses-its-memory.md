---
id: 519
title: openSU loses its GPU device when the stage's picture shrinks under a running game
status: resolved
symptom: VK_ERROR_DEVICE_LOST and a GPUVM fault in openSU right after Gamescope streams a smaller size
state_items: []
tags: [stage, capture, gpu]
created: 2026-12-24
updated: 2026-12-24
---

Seen on 2026-12-24 on Fedora while proving issue 490: with a 3840 x 2160 game on the stage, its output went back to
1920 x 1080 and openSU read unmapped memory on the GPU, lost its device and exited, the game with it.

## Cause

`src/stream/stage_link_pipewire.cpp` `handOver` gave out frames on PipeWire's own descriptor of the buffer. A
renegotiation closes that descriptor, and a new buffer can take its number. The shell's picture (`HostedPicture`) queues
frames for its next draws, so a queued 4K frame could be imported from a 1080p buffer and read past its end. Remote play
copied the descriptors of the frames it kept; the shell did not. Any renegotiation could do it, a guest's size ask too.

## Fix

The link opens a descriptor of its own for each buffer, shared by the frames handed out from it, so a frame's memory
lasts as long as its `owner` is held.

Checked with `tools/stage_frames.py`, which now holds a frame while the link asks for another size: before, 8 of 8 held
frames lost their memory, after, 8 of 8 kept it. In the running product a 4K game stayed whole through 11 shrinks and 10
growths of the output, with no fault in the kernel's log. The crash itself was seen once and its run was not repeated on
the old code.
