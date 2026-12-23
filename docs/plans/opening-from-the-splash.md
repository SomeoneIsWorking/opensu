---
id: 437
title: openSU's session opens from the boot splash's picture
status: in-progress
created: 2026-12-23
---

# openSU's session opens from the boot splash's picture

The openSU half of openSU OS's boot and session animation (opensu-os plan 31, asked by the user 2026-12-23): the
splash holds the screen until openSU's first frame, which cut straight to the home screen.

`app::OpeningSplash` draws the OS splash over the shell's first frames, pixel for pixel where Plymouth drew it, its ring
moving, until the library and its tiles' pictures are there (3 s at most), then fades it out over 0.4 s of drawn
frames, so a slow frame does not skip the fade. The pictures are read from openSU OS's Plymouth theme; on a system
without that theme, and outside the login session, nothing is drawn.

Shown 2026-12-23 in a hidden login-session run with the theme bound in: the splash from the first frame, its ring moving
until the home had its tiles (0.45 s), then the fade. Left: seen on the Ally with the image that carries the theme.
