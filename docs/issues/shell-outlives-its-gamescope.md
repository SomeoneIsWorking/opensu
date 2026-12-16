---
id: 326
title: The shell keeps running after the Gamescope it runs in dies
status: resolved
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
explicit-sync release point that only the dead compositor could signal. The same run with
`DISABLE_GAMESCOPE_WSI=1`, as the login session gives the shell, blocked the same way in Mesa's
`x11_acquire_next_image` (`wsi_drm_wait_for_explicit_sync_release`), so the layer is not the cause. SDL turned systemd's
SIGTERM into a quit event, but the loop that reads it never came back from the acquire.

Cause: SDL's Vulkan GPU backend (`src/gpu/vulkan/SDL_gpu_vulkan.c`,
`VULKAN_INTERNAL_AcquireSwapchainTexture`) acquires with an endless timeout, and Mesa's explicit-sync
wait, on X11 and Wayland alike, never watches the display connection, so a shell whose compositor
dies holding its images blocks forever.

The same steps with the fork at `10d5db2f` as the outer Gamescope ended the shell at once, but only
because Xlib's fatal I/O handler exited it when the stage's X server went too; that is luck of
timing, not the shell noticing its display.

## Fixed (2026-12-16, Fedora)

The SDL fork (`8061a49d`) acquires in 100 ms slices; on each timeout it asks the video driver
whether the display connection has hung up (X11: the Xlib socket polls `POLLHUP`/`POLLERR`;
Wayland: `wl_display_get_error` or the same poll), and fails the acquire when it has, so gpu2d
throws and the shell ends.

Proof (`scratch/i326/`), each an ordinary run with `DISABLE_GAMESCOPE_WSI=1` in the installed
0.7.2-177 Gamescope at 1280x720, on the home screen, then `kill -9` of that Gamescope:

- with the previous SDL (`7b86d2a8`, `LD_PRELOAD`): the shell was still alive 20 s later, the unit
  in `deactivating (stop-sigterm)`, its main thread in `x11_acquire_next_image`;
- with the fixed SDL: the shell logged its run-end lines 0.1 s after its X display was lost and the
  unit was inactive within 2 s; with Nuclear Throne on the stage it was inactive within 4 s.
