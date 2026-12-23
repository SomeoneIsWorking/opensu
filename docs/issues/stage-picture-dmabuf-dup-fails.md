---
id: 312
title: The stage's picture stays blank after one failed DMA-BUF import
status: resolved
symptom: "[stage:error] cannot show the stage's picture: cannot wrap a DMA-BUF plane: Could not duplicate the DMA-BUF's file descriptor", then no picture of the stage
state_items: []
tags: [stage, gamescope, dmabuf]
created: 2026-12-15
updated: 2026-12-15
---

# The stage's picture stays blank after one failed DMA-BUF import

Seen once on 2026-12-15 (Fedora, a proof run of plan 285 in a nested headless Gamescope, the
browser on the stage), at 19:30:14Z:

```
[stage:error] cannot show the stage's picture: cannot wrap a DMA-BUF plane: Could not duplicate the DMA-BUF's file descriptor
```

The following runs of the same steps showed the picture, so it has not been reproduced.

What is known:
- The text is SDL's (`SDL_gpu_vulkan.c`, the DMA-BUF import): `fcntl(fd, F_DUPFD_CLOEXEC, 0)` on the
  plane's fd failed. SDL drops errno, so it is not known whether the fd was already closed (EBADF,
  the capture releasing the buffer before the import) or the process was out of fds (EMFILE).
- `ShellApp::stagePicture` sets `stagePictureRefused_` on any failure and does not try again until
  the stage leaves the front. So a single failed import of one frame blanks the stage for as
  long as it stays in front.

To do: log errno beside the error where the plane is wrapped (`HostedPicture`), and tell a failure
of one frame's import apart from the GPU or session refusing DMA-BUFs. Only the second should stop
the stage's picture for good.

## Fix

- The SDL fork's DMA-BUF import puts errno in its error (fork ea3af09f7a, pinned by this change;
  the pin also takes the fork's earlier daa4eb883c, a Vulkan surface lost while its swapchain is
  made being made again on the next acquire).
- `HostedPicture::view` treats a frame the device cannot sample as that frame's failure: the last
  picture stays, the next frame is tried. A run of failed frames is logged once as it starts, with
  the error, and once as frames show again. `ShellApp::stagePicture` still stops for good only when
  the picture cannot be set up (no DMA-BUF sampling, no stage capture).
- Shown 2026-12-15 (Fedora, a nested stage, the browser on a local page). A proof shim in scratch
  made SDL's `fcntl(F_DUPFD_CLOEXEC)` fail with EBADF for four frames. The log said "cannot show a
  frame of the stage's picture: cannot wrap a DMA-BUF plane: Could not duplicate the DMA-BUF's
  file descriptor: Bad file descriptor", then 0.5 s later "the stage's frames show again after 4
  that could not". A tap afterwards opened cover3.jpg on the stage, as it does without the shim.

The closed descriptor's cause was found on 2026-12-23: the stream had renegotiated while the frame waited (515).
