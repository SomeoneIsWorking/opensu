---
id: 515
title: A stage frame waiting to be drawn while Gamescope changes the stream's size is read from another buffer
status: resolved
symptom: "openSU stops with VK_ERROR_DEVICE_LOST and the kernel logs a page fault of openSU's as a guest joins; or one [stage:error] Could not duplicate the DMA-BUF's file descriptor"
state_items: []
tags: [stage, gamescope, dmabuf, remote-play, crash]
created: 2026-12-23
updated: 2026-12-24
---

# A stage frame waiting to be drawn while Gamescope changes the stream's size is read from another buffer

Found 2026-12-23 on Fedora (RX 6700 XT) while measuring issue 500 with a hidden host: in 3 of 5 runs of one build the
host's openSU stopped as its guest joined.

## Observed

- The guest's size renegotiates the stage's capture from 3840x2160 to 1280x720. Within 15 ms of it the kernel logs page
  faults of openSU's on addresses just past a mapping, 2 s later `ring gfx_0.0.0 timeout`, and openSU's next submit says
  `VK_ERROR_DEVICE_LOST`. The ring reset, and no other program lost its device.
- Builds from before the change for 500 log `Could not duplicate the DMA-BUF's file descriptor` at the same moment.

## Cause

`HostedPicture` kept a frame between its arrival and its draw on Gamescope's own descriptors, which PipeWire closes when
the stream renegotiates, held or not. The import then finds the number closed (the error 312 logs) or given to a new,
smaller buffer, which it reads as a picture of the old size.

## Fix

`HostedPicture` kept each frame on descriptors of its own first; now the link that hands the frames out does it for
every holder (issue 519), and `HostedPicture` queues them as they come.

Shown 2026-12-23 (Fedora): five joins of the kind that failed, no `cannot show a frame` and no page fault.
