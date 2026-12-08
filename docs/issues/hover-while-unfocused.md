---
id: 244
title: Painted Wall hovers under the pointer while another app has focus
status: resolved
created: 2026-12-07
updated: 2026-12-08
---

# Painted Wall hovers under the pointer while another app has focus

Closed 2026-12-08 at the player's word: fixed in code, not seen on the Mac.

The player, 2026-12-08 (device not stated), on the Mac checks still pending for this and issue 197: "ok close these".


The player, 2026-12-07 (MacBook Air): with the mouse used (on macOS) while another app has focus,
Painted Wall's hover sounds still play, so the pointer still moves inside Painted Wall when it is not
focused.

macOS (and KDE) send pointer motion to the window under the pointer whether or not it has keyboard
focus. `ShellWindow` (`src/app/shell_window.cpp`) turns every `SDL_EVENT_MOUSE_MOTION` into a pointer
move, so the menus hover and play their hover sound while the player works in another app.

Since 2026-12-07 the window drops the desktop's pointer motion while it lacks keyboard focus
(`ShellWindow::hasFocus`), and does not read the mouse's position then. Clicks still go through, so a
click brings the window forward as before. The control channel's posted pointer events carry their
own mouse id (`ShellWindow::postedMouse`) and still move the pointer in an unfocused or hidden
window: a hidden run logs `pointer shown` and redraws the hover after `POST /pointer move`.
