---
id: 312
title: The stage's picture stays blank after one failed DMA-BUF import
status: open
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
