---
id: 417
title: A touch on a button turns the camera when the game holds the mouse
status: investigating
symptom: Touching "CLICK ME or PRESS Q" in a Hello Neighbor mod moves the camera behind it instead of clicking
state_items: []
tags: [input, touch, gamescope]
created: 2026-12-22
updated: 2026-12-23
---

# A touch on a button turns the camera when the game holds the mouse

Reported 2026-12-22 (the Ally, openSU 0.7.2-406): the vgnUltimateMod welcome screens in Hello Neighbor could
not be dismissed by touching their button; the camera behind them turned. Q, from openSU's keyboard, works.

Known: Gamescope's touch mode is Left by default, and openSU sets no other. A touch there moves the pointer to
the finger and presses the left button (`wlserver.cpp:wlserver_touchdown`); the game gets no touch.

Cause of taps that stop clicking, measured on the Ally: two fingers whose touches overlapped each pressed the
left button, and Gamescope released it once. wlroots counts the presses and tells the client of a release only
when none is left, so the button stayed down and no later tap was a new click. openSU kept its own copy of the
stuck press (`ShellWindow::pointerHeld_`) and pressed the button in the game again each time a menu closed.

Fix: in the Gamescope fork (a313b86a), a new finger lets go of the click before it presses, and only the finger
that owns the click releases it.

Left: two overlapping fingers and then a tap that clicks, in the running product. Also whether the mod's first
screen takes a click at all: it was seen before the stuck button was known.

2026-12-23: the game's own bindings (`Config/DefaultInput.ini`) give the left mouse button to `InputApply`, use the held
item, which is L1 on a pad; picking up is E or R1. A mod that waits for the mouse button itself needs a button mapped to
Left click, and that should be a spare one (a back button), so R1 keeps picking up.
