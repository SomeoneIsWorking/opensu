---
id: 264
title: KDE's on-screen keyboard pops up when Painted Wall starts
status: fixed
created: 2026-12-08
updated: 2026-12-08
---

# KDE's on-screen keyboard pops up when Painted Wall starts

The player, 2026-12-08 (device not stated; KDE with a touchscreen, so the Ally's desktop): "KDE
keyboard pops up when I start it".

Expected: no desktop keyboard at start; Painted Wall types with its own keyboard (the pad's grid
and wheel), and a keyboard's keys type into a focused field.

## Cause

`app/shell_window.cpp:ShellWindow` started SDL text input for the window's whole life. Since
ae5e5988 the window is a Wayland one on a Wayland desktop (`ally-blurry-icon-size.md`), and there
SDL's text input enables `zwp_text_input_v3`, which KWin answers with its on-screen keyboard after
a touch. SDL has no switch to keep the protocol off while text input runs. On Xwayland the same
call was harmless.

## Fix

`ShellWindow::takeText(typing, screenKeyboard)`: the window takes typed text only while a focused
field is typed on a keyboard (`Navigator::typing` and the keyboard last used) or a field asks for
the system's keyboard (`KeyboardPad::systemTyping`, Android's). The pad and fingers type through
Painted Wall's own keyboard, which needs no text input. Limit: with a field already focused by the
pad, the first key typed on a keyboard switches text input on and its character is not typed.

Shown on the Ally 2026-12-08: on the 23:00 build KWin's `/VirtualKeyboard` `visible` turned true a
second after start; on the fix it stays false for eight seconds after start and with Search's
field focused, and the Home screen shows no keyboard.
