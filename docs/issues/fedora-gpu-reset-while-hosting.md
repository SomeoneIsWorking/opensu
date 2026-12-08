---
id: 259
title: This PC's GPU reset while hosting a stream
status: open
created: 2026-12-08
updated: 2026-12-08
---

# This PC's GPU reset while hosting a stream

Found 2026-12-08 on this PC (Fedora, RX 6700 XT, KDE Wayland) while it hosted Roboquest for the
Ally, about a minute into the stream, the game on its title menu.

## Observed

- Kernel: `ring gfx_0.1.0 timeout` in `kwin_wayland` at 20:12:51, the ring reset failed, then a
  MODE1 reset of the whole GPU; `plasmashell` timed out on `gfx_0.0.0` right after.
- The host Painted Wall lost its device (`vkQueueSubmit VK_ERROR_DEVICE_LOST`, "this context is
  innocent") and exited; the stage and the game closed with it.
- Earlier the same day `gfx_0.0.0` timed out twice in AstroBot (17:47, 18:15), each mended by a ring
  reset alone.

## Not known

What hung kwin: the stage's PipeWire capture, the VA-API encode beside it, or nothing of ours.
The device coredump (`/sys/class/drm/card1/device/devcoredump/data`) was written at the reset.

## Next

Reproduce: host the same game again and watch `journalctl -k` for a ring timeout; on one, read the
devcoredump's ring contents for the submitting process.

Not seen again 2026-12-08 20:49 to 20:50: Roboquest hosted for the Ally for a minute from a
Painted Wall in a headless Gamescope (no KWin in the capture path), no ring timeout in the kernel log.
