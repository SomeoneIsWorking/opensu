# Gamescope aborts when a remote player's capture ends, taking Painted Wall's Steam with it

Status: fixed in the Gamescope fork (a6bb62f4); a remote session's end on the installed host is the proof still to come.

Seen 2026-12-02 on Fedora (host unit `paintedwall-1796193381`, Isolated Steam): the Mac guest
ended remote play of Roboquest at 06:40:27 UTC. Painted Wall closed the game and disconnected from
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
