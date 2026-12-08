---
id: 239
title: Hide the pointer while a controller is used
status: in-progress
created: 2026-12-06
---

# Hide the pointer while a controller is used

The player, 2026-12-06 (Fedora desktop): the mouse pointer can hide while a controller is used.

## Design

- The mouse pointer is hidden over Painted Wall as soon as a controller is used, and shows again the
  moment the mouse moves or a touch lands; the device last used decides (`input::LastDevice`).

## State

- Built: `ShellApp::handlePointer` shows the pointer only while `input::LastDevice` is not a pad
  (`ShellWindow::showPointer`); on the ROG Ally the log turns `pointer hidden` on a pad press and
  `pointer shown` on a mouse move. Not yet seen on a screen with a real mouse.
