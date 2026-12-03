# The mouse cursor is huge and low resolution

Reported 2026-12-03 (device not stated; Fedora desktop likely): the mouse cursor is huge and low
resolution in Painted Wall; is it an X11 issue?

## Observed

The pointer over Painted Wall's window is far larger than the desktop's and blurry.

## Known so far

- Painted Wall sets no cursor of its own; it is the system cursor as SDL shows it.
- The Fedora install loads only X11 libraries: SDL runs on Xwayland, though the bundled SDL has
  its Wayland driver. The output is scaled 2.5×, cursor theme breeze_cursors.
- Cause not yet traced.
