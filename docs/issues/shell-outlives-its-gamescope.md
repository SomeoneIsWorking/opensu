---
id: 326
title: The shell keeps running after the Gamescope it runs in dies
status: investigating
created: 2026-12-16
updated: 2026-12-16
---

# The shell keeps running after the Gamescope it runs in dies

Seen 2026-12-16 on Fedora: an ordinary openSU run inside a headless Gamescope, under a
`systemd-run --user` unit. `kill -9` of that Gamescope left the shell running. The unit sat in
`deactivating (stop-sigterm)` for more than 11 s, until the shell was killed by hand.

Expected: a shell that loses its display ends, so its unit or session ends with it.

## Reproduced and traced (2026-12-16, Fedora, `scratch/i326/`)

An ordinary run (shell built from `f4a264e6f`'s tree) in the installed 0.7.2-177 Gamescope at 1280x720,
Absolute Drift launched on the stage, then `kill -9` of that Gamescope: the unit stayed
`deactivating (stop-sigterm)` with the shell and `gamescopereaper` alive; the stage ended and
started again on its own. The shell's main thread (`gdb`, `shell-stacks.txt`) was blocked in
`SDL_WaitAndAcquireGPUSwapchainTexture` (gpu2d `GpuWindow`, SDL's `vkAcquireNextImageKHR` with an
endless timeout), through the Gamescope WSI layer into Mesa 26.2.8's
`wsi_wl_swapchain_acquire_next_image_explicit`, waiting in `drmSyncobjTimelineWait` for an
explicit-sync release point that only the dead compositor could signal. SDL turned systemd's
SIGTERM into a quit event, but the loop that reads it never came back from the acquire.

Cause: a Wayland swapchain with explicit sync waits for a buffer release with no bound, and nothing
in that wait (Mesa's WSI, the Gamescope WSI layer, SDL) watches the display connection, so a shell
whose compositor dies mid-frame blocks forever.

The same steps with the fork at `10d5db2f` as the outer Gamescope ended the shell at once, but only
because Xlib's fatal I/O handler exited it when the stage's X server went too; that is luck of
timing, not the shell noticing its display.

Proper fix, not built: the acquire must end when the display connection dies. In the Gamescope
fork's WSI layer (`layer/VkLayer_FROG_gamescope_wsi.cpp`, ours), `AcquireNextImageKHR` with an
endless timeout could wait in bounded slices and return `VK_ERROR_SURFACE_LOST_KHR` once its
`wl_display` has an error; or Mesa's explicit-sync wait could watch the display fd beside the
syncobj (upstream). The shell would then see the acquire fail and end.
