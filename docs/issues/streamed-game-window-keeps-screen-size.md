---
id: 448
title: A low-resolution game streams with a border the guest cannot remove
status: resolved
created: 2026-12-23
updated: 2026-12-23
---

# A low-resolution game streams with a border the guest cannot remove

Two hidden openSUs on Fedora, Kirby & the Amazing Mirror played on one from the other, 1280x800: the
picture was 1125x750 in the middle of the guest's screen, not 1200x800.

Cause: such a game is streamed at its own 240x160 and its runner leaves fullscreen and fixes its
window to that (`SdlRunnerWindow::resize`). The runner is an X11 window on the stage. Gamescope's
`handle_net_wm_state` noted for itself that the window had left fullscreen but never changed
`_NET_WM_STATE` on the window, which is how a client learns it. SDL went on taking the window for
fullscreen and dropped its size hints and the resize, so it stayed 1280x800 and was shrunk, bars and
all, into the stream.

Fix: the fork writes the state back to the window (57170b66, `publish_net_wm_state`). A first try on
the Wayland side (e833bd05) was reverted: the window is not a Wayland one.

Shown 2026-12-23 with two hidden openSUs, Kirby & the Amazing Mirror played from one on the other at
1280x800: the picture is 1200x800, all of the height, its bars only at the sides.
