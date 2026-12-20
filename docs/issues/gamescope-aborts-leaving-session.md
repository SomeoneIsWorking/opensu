---
id: 321
title: Gamescope aborts in sd-bus when the player leaves openSU's session
status: resolved
created: 2026-12-16
updated: 2026-12-16
---

# Gamescope aborts in sd-bus when the player leaves openSU's session

Status: fixed in the Gamescope fork (42729e4d) from the core dump and the code; a race, not reproduced on demand.

Seen 2026-12-16 10:09:57 on the Ally (opensu-os, systemd 262.2, seatd 0.9.3): the player switched
from openSU's session back to the desktop (`opensu-session-select restore`). systemd stopped
`opensu-5063-compositor.scope`, and Gamescope (pid 5099) aborted. The core dump is
`coredumpctl info 5099`:
`bus-socket.c:1458: assert((size_t) k <= need - bus->rbuffer_size)` in
`bus_socket_read_message` ← `bus_process_internal` ← libseat `dispatch_and_execute` ←
wlroots `libseat_event` ← `wl_event_loop_dispatch` ← `wlserver_run`, on the main thread.
Just before it, `gamescope-session.log` read "libseat logind.c:175 Could not close device: Bad
message" and "Failed to close device 31".

Expected: leaving the session stops Gamescope cleanly, with no core dump.

Cause: in the Gamescope fork, `steamcompmgr_main`'s teardown runs `IBackend::Set(nullptr)` on the
xwm thread without the wlserver lock. `finish_drm` → `wlsession_close_kms` →
`wlr_session_close_file` releases the DRM device over libseat's logind sd_bus. Meanwhile the main
thread dispatches that same bus under the lock in `wlserver_run`. The xwm thread's call read the
bus's buffer during the main thread's `recvmsg`, so `rbuffer_size` grew under it and the
assertion fired. In the core the xwm thread (5134) has already returned from `IBackend::Set` and
waits in the `wlserver_lock` that follows it.

Fix: `wlsession_close_kms` (src/wlserver.cpp) takes the wlserver lock around the release. Both
of its callers (startup's failure path and `finish_drm`) run without that lock.

Shown 2026-12-16 on the Ally (0.7.2-173 with the fork at 42729e4d): four rounds of Switch to session
mode and Guide › Switch to desktop. Each compositor scope stopped within a second, with no core dump
and no "Could not close device" in `gamescope-session.log`. The same day at 03:14, before this
fix, a scope stop timed out after 5 s and was SIGKILLed. That fits a ReleaseDevice reply read by
the main thread while the xwm thread waited for it, but its cause is not proven.
