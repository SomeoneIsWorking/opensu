---
id: 193
title: The on-screen keyboard shows while typing on a keyboard
status: resolved
created: 2026-12-03
updated: 2026-12-06
---

# The on-screen keyboard shows while typing on a keyboard

Reported 2026-12-03 (device not stated): the daisy wheel shows with keyboard prompts, though no
on-screen keyboard is needed when a keyboard is in use.

## Observed

A text field (the search card) opens the daisy wheel even when the player is using a physical
keyboard, and the wheel's hints then show key caps (Esc, Enter, [ ]).

## Expected

With a keyboard in use, a field takes the typing directly and no on-screen keyboard shows; the
wheel is for a pad (or touch).

## Fix

`src/app/keyboard_pad.cpp:KeyboardPad::open` opened the wheel whatever the last input was. With the
keyboard last (`input::LastDevice`) it now only starts editing the field, which takes the keys
directly, and `follow` puts away a wheel that is up once keys are used.

Shown on the Ally 2026-12-06: Search opened after a key shows the field alone with Esc and Enter
hints, typed text going in ("zel", `/keyboard/type` answers 409: not open); opened after a pad
button it shows the daisy wheel as before.
