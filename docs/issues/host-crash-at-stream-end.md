---
id: 257
title: The host crashes when a stream ends
status: fixed
created: 2026-12-08
updated: 2026-12-08
---

# The host crashes when a stream ends

Found 2026-12-08 (Fedora host, Ally guest, Roboquest): the guest ended remote play and the host's
Painted Wall died of SIGSEGV in `pw_stream_queue_buffer`, called from
`PipeWireStageLink::onReturned` on PipeWire's loop thread, while the main thread was destroying
the stage picture.

## Cause

`stream/stage_link_pipewire.cpp`: at the session's end the host asks Gamescope for 0x0, which
renegotiates the link, and PipeWire frees the stream's buffers (`remove_buffer`). Frames the
encoder and the stage picture still held came back afterwards through `Returns::give`, and
`onReturned` queued the freed `pw_buffer`s.

## Fix

The link keeps the stream's live buffers, each with the serial it was added under; a frame given
back is queued only when its buffer is still the one handed out. Shown on the same pair: the
session ended, the host asked for 0x0 and closed Roboquest, and kept running.
