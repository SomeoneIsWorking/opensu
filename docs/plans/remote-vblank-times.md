---
id: 74
title: Real vblank times for the remote guest's frame pacing
status: in-progress
created: 2026-11-13
---

# Real vblank times for the remote guest's frame pacing

Asked for 2026-11-13, from the frame generation pacing work (`remote-frame-generation.md`).

## Target

`frame_gen::PacedFrames::vblank` gets the time the display showed the shell's last frame, or the
next vblank's, on every platform the remote guest runs on, instead of the clock when the shell
loop asks for a picture. `framegen::CFramePacer` takes its vblank grid from the latest time it is
given (fork `framegen/include/framegen/FramePacer.h`), so a time seen late moves the grid: in
`p-pin` one present seen 0.3 ms late left every later in-between 0.25 ms (t 0.507) off the half
step for the rest of the run, and in `remote-skipped-capture` (fork `framegen/tests/data/`)
presents up to 10 ms late make any snap of the claimed vblanks onto that grid show content a
refresh off at 48 vblanks, against 13 without the snap. Gamescope gives the pacer real vblank
times and shows neither. Proven when a remote run's in-betweens sit within 0.005 of t 0.5 outside a step's re-align, a
late shell pass (a stall in the loop) included.

## How it works on Linux

- The SDL fork's Vulkan backend numbers each present of a window (`VK_KHR_present_id`) and
  `SDL_WaitForGPUPresent` waits for one to be on screen (`VK_KHR_present_wait`), where the device was
  made with `SDL_PROP_GPU_DEVICE_CREATE_VULKAN_PRESENT_WAIT_BOOLEAN` and the driver has both.
- `gpu2d::GpuWindow::watchPresents` waits for them on a thread of its own and `lastShown` gives the last
  one's number and time. The time is the wait's return, so late by a wake, never by the shell's loop.
- `display::VblankClock` keeps the display's grid from those times, on the earliest of the last 64
  waits, since a wake is late and never early, and gives the vblank the next present is for: one refresh after
  the present before's, whatever moment the loop asks, and more when the loop was too late for it.
- `ShellWindow::nextVblank` is that while the display paces the window (`displayPaces`), and the clock
  as before for a hidden window, one paced by the timer, or a driver without the extensions.
  `ShellApp` gives it to `RemotePlay::takePicture` while frames are generated.

## Options weighed

- Linux, Vulkan: `VK_KHR_present_id` and `VK_KHR_present_wait` in the SDL fork's Vulkan backend: an
  id on each present and an SDL call that waits for the id to be shown, with the time it returns
  taken as the vblank; Mesa's X11 and Wayland WSI and NVIDIA's driver to be checked for it on the
  guest's versions. A wait gives the moment it returns, not the display's timestamp, so it is late
  by a wake but never by the shell loop.
- Linux, `VK_GOOGLE_display_timing`: the display's own present times (`actualPresentTime`), also in
  the SDL fork's backend; which drivers offer it on X11 and Wayland to be checked.
- Linux, Wayland: `wp_presentation` feedback on the SDL window's `wl_surface`
  (`SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER`), requested before each present on its own event
  queue, gives the compositor's presentation time and refresh. Outside Vulkan, so it works whatever
  the driver, but only on Wayland, and the feedback must land on the commit the WSI makes.
- Windows: the guest draws through SDL GPU on Vulkan too; `VK_KHR_present_wait` is in AMD's and
  NVIDIA's Windows drivers (to be checked per vendor); DXGI frame statistics are out of reach
  without a D3D swapchain.
- Android: `VK_GOOGLE_display_timing` (Android's own extension) or `AChoreographer`'s vsync
  callback, which gives the vsync time and the next ones.
- Every platform without one of these keeps today's time.

## Order

1. Linux through present wait, as above.
2. Its proof: a remote run with a stalled loop pass logged.
3. Android through `VK_GOOGLE_display_timing` or `AChoreographer`; Windows as Linux, where AMD's and
   NVIDIA's drivers have the extensions.
4. `VK_EXT_present_timing`, which gives the display's own times, in place of the wait where a driver
   has it (Mesa 26.3 does).

## State

Steps 1 and 2 are done for Linux. Shown 2026-12-23: a shown guest in a headless Gamescope at 60 Hz, a hidden host on
the same PC streaming a 60 fps game at 30, openSU's generator. The vblanks given stepped by whole refreshes within
0.07 ms (p99) while the loop's own time wandered by 1.5 ms. Where the stream came evenly, 697 of 746 in-betweens were
within 0.005 of t 0.5, the rest at the start and around four 40 ms stops of the whole process; after each stop t was
back at 0.5 within a few frames.

Two things beside the vblank times still cost pictures: `ready-need-held-by-one-stall.md` (479) and
`thirty-a-second-stream-comes-unevenly.md` (480).

Not shown: a real display, where the wait is the driver's own, and a guest on another machine. Steps 3 and 4 are not
started.
