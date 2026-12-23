---
id: 239
title: Hide the pointer while a controller is used
status: done
created: 2026-12-06
updated: 2026-12-23
---

# Hide the pointer while a controller is used

The player, 2026-12-06 (Fedora desktop): hide the mouse pointer while a controller is used.

## Design

- The mouse pointer is hidden over openSU as soon as a controller is used, and shows again the
  moment the mouse moves or a touch lands; the device last used decides (`input::LastDevice`).

## State

- Built: `ShellApp::handlePointer` shows the pointer only while `input::LastDevice` is not a pad
  (`ShellWindow::showPointer`); on the ROG Ally the log turns `pointer hidden` on a pad press and
  `pointer shown` on a mouse move. Not yet seen on a screen with a real mouse.

## Shown (2026-12-16)

The player's own openSU on the Fedora desktop, with its real mouse and pads, logged `pointer hidden`
on a pad's press and `pointer shown` on the mouse's next move over a hundred times (`opensu.log`,
105 shown), and the Ally's 232 times.
