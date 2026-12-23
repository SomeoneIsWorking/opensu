---
id: 192
title: The mouse cursor is huge and low resolution
status: resolved
created: 2026-12-03
updated: 2026-12-23
---

# The mouse cursor is huge and low resolution

Reported 2026-12-03 (device not stated; Fedora desktop likely): the mouse pointer is huge and low
resolution in openSU, perhaps an X11 matter.

## Observed

The pointer over openSU's window is far larger than the desktop's and blurry.

## Known so far

- openSU sets no cursor of its own; it is the system cursor as SDL shows it.
- The Fedora install loads only X11 libraries: SDL runs on Xwayland, though the bundled SDL has
  its Wayland driver. The output is scaled 2.5×, cursor theme breeze_cursors.
- Cause not yet traced.

## Cause and fix (2026-12-03)

The shell ran inside a nested Gamescope at the monitor's 3840x2160 on a desktop scaled 2.5x: the
cursor was Gamescope's, an image in its own pixels which KWin scaled up 2.5x. Since the shell runs
as a window of the desktop's own ([shell-outside-gamescope](../plans/shell-outside-gamescope.md)),
the cursor is the desktop's. Not yet seen on the Fedora desktop: the running copy there was started
before the change and needs a restart.

## Shown (2026-12-16)

The window on the Fedora desktop is the desktop's own (native Wayland, sized in its points: 1536x864
usable of 3840x2160 at 2.5), with no Gamescope between it and the desktop, so no scaled cursor
picture is left to draw: the cursor is KWin's.
