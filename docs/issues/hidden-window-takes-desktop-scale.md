---
id: 472
title: A hidden run's window is larger than asked for on a scaled desktop
status: resolved
created: 2026-12-23
updated: 2026-12-23
---

# A hidden run's window is larger than asked for on a scaled desktop

Found 2026-12-23 on Fedora, whose television is scaled 2.5 times: a hidden run told to be 1080 x 2400 pixels with
2.625 pixels to a dp drew 2700 x 6000, so a phone's screen came out as a tablet's. `environment.md` says
`OPENSU_WIDTH` and `OPENSU_HEIGHT` are pixels in a hidden run.

Cause: `gpu2d`'s `openWindow` asked for the desktop's full pixel density for a hidden window too, and Wayland then counts its
size in the desktop's points. A hidden window no longer asks for it. The same run set to 1280 x 800 now gives a frame of
1280 x 800 on that desktop.
