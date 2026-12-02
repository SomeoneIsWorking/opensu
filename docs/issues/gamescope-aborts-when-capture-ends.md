# Gamescope aborts when a remote player's capture ends, taking Painted Wall's Steam with it

Status: open.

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
