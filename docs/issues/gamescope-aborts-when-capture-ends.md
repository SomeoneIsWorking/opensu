---
id: 150
title: Gamescope aborts when a remote player's capture ends, taking openSU's Steam with it
status: resolved
created: 2026-12-02
updated: 2026-12-23
---

# Gamescope aborts when a remote player's capture ends, taking openSU's Steam with it

Status: fixed in the Gamescope fork (a6bb62f4) from the core dump and the code; not reproduced on demand.

Seen 2026-12-02 on Fedora (host unit `opensu-1796193381`, Isolated Steam): the Mac guest
ended remote play of Roboquest at 06:40:27 UTC. openSU closed the game and disconnected from
Gamescope's PipeWire stream, and Gamescope aborted:
`pipewire.cpp:57: void destroy_buffer(struct pipewire_buffer *): Assertion 'false' failed.`
The session restarted Gamescope (status 134), and the isolated Steam, whose only display was that
Gamescope, was gone. Once in about 28 capture teardowns in that day's log.

Expected: ending a remote session leaves Gamescope and Steam running.

Cause: in the Gamescope fork, the compositor thread dequeues capture buffers
(`dequeue_pipewire_buffer` → `request_buffer` → `pw_stream_dequeue_buffer`) while the PipeWire
loop runs on its own thread without a lock. When the consumer leaves, the loop's `remove_buffer`
frees a buffer it sees as idle while the compositor thread is dequeuing that same buffer; the freed
buffer is later destroyed again and its type reads as neither memfd nor DMA-BUF.

Evidence: the core dump of the abort (pid 407643) has it on the PipeWire thread, in the nudge
handler destroying a pushed buffer whose PipeWire buffer was removed. Three SIGSEGVs the night
before are on the compositor thread in `vulkan_screenshot`: one in a headless test host
(pid 3864783), and two in the installed host (pids 3912127, 3975847) 1 to 2 s after a remote
session's capture ended, each followed by "the isolated Steam client is gone". The binary has no symbols, so it isn't proven that the texture was a freed capture
buffer's; the capture path (`paint_pipewire`) is the likely caller. 400
connect and disconnect cycles of a GStreamer `pipewiresrc` against a headless Gamescope didn't
crash it; the window is narrow.

Not reproduced on demand: 60 remote sessions started and ended by the hidden host-and-guest
harness on the old Gamescope (1056d46e prefix) didn't crash it either. After the fix, 300
`pipewiresrc` cycles all got their frames, 300 frames still took 5.0 s at 60 Hz as before, and the
Mac guest ended 10 Roboquest sessions on the installed host (unit `opensu-1796199586`) with
Steam up for each next start. At about 1 crash in 28 ends before, 10 clean ends don't prove it;
a crash of this kind after a6bb62f4 reopens this.

Resolved 2026-12-23 on Fedora's own record since the fix. The user journal from 2026-12-03 on has 130 captures that
took frames and ended, and neither `destroy_buffer` nor "the isolated Steam client is gone"; at the old rate, about 1 in
28, a run that long without a crash has a chance of 1 %. The core dumps of that time have no Gamescope abort of this
kind. One, 2026-12-16, is a Gamescope of the hidden test harness that was already exiting: PipeWire's thread made a
capture buffer's texture while `main` was ending the children. It took no game or Steam with it.
