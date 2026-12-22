---
id: 417
title: A touch on a button turns the camera when the game holds the mouse
status: investigating
symptom: Touching "CLICK ME or PRESS Q" in a Hello Neighbor mod moves the camera behind it instead of clicking
state_items: []
tags: [input, touch, gamescope]
created: 2026-12-22
updated: 2026-12-22
---

# A touch on a button turns the camera when the game holds the mouse

Reported 2026-12-22 (the Ally, openSU 0.7.2-406): the vgnUltimateMod welcome screens in Hello Neighbor could
not be dismissed by touching their button; the camera behind them turned. Q, from openSU's keyboard, works.

Known: Gamescope's touch mode is Left by default, and openSU sets no other. A touch there moves the pointer to
the finger and presses the left button (`wlserver.cpp:wlserver_touchdown`); the game gets no touch.

Likely, not measured: the mod shows its screen while the game still holds the mouse to look around, so the
pointer's jump is read as looking and the press does not land on the button.

To settle it: with that screen up, read `GAMESCOPE_CURSOR_VISIBLE_FEEDBACK` and whether the pointer is locked,
then click the button with a real mouse. If a mouse fails too, the mod is at fault. If a mouse works, the fault
is in how the touch becomes a click.
