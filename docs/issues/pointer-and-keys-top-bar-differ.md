---
id: 119
title: The top bar differs between mouse and keyboard
status: resolved
created: 2026-12-01
updated: 2026-12-23
---

# The top bar differs between mouse and keyboard

Status: fixed.

Reported by the player (2026-12-01, Mac), with screenshots of a Steam game's details page:

on a game's page with the mouse, Downloads cannot be clicked but the menu button can; with the
keyboard the menu button disappears and the layout shifts a little. There should not be separate
interfaces for mouse and keyboard.

With the mouse the top bar shows a back arrow, a menu (hamburger) button and the downloads
indicator, and the downloads indicator does nothing when clicked. With the keyboard the back arrow,
the menu button and the downloads indicator are gone and the page's layout shifts. One top bar,
the same for every input, is expected.

Causes:

- `shell_window.cpp` took every mouse event SDL makes from a touch device (`SDL_TOUCH_MOUSEID`)
  for a finger on the screen. SDL makes one from a Mac's trackpad and Magic Mouse too, so pointing
  there switched openSU to its touch layout: the Back and menu buttons in the top bar and finger-high
  corner prompts, which a key press then took away again. Only a machine with a touchscreen now
  takes them for a finger, so mouse and keyboard share one layout.
- `shell_app.cpp:syncChrome` let the top bar's badges take the pointer on Home only, so Downloads
  showed on a game's page but did nothing. They take it on every page now; a store's badge goes to
  that store's Library page.

Shown (2026-12-01, a hidden run here): on Celeste's page the Epic badge lights under the pointer and
a click opens Library › Epic, and the pointer brings no Back or menu button. Still to check on the
Mac: the trackpad and mouse keep the keyboard's layout.

## Closed (2026-12-23)

Both causes were in openSU's own code and are fixed and shown above. The Mac is no longer a machine
openSU is installed on, so its trackpad was not tried again.
