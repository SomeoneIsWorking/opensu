---
id: 157
title: Bind a controller button to a keyboard key, as Steam's controller settings do
status: done
created: 2026-12-02
---

# Bind a controller button to a keyboard key, as Steam's controller settings do

Asked for 2026-12-02 (ROG Ally): a binding UI like Steam's is needed, to bind a back
button to the keyboard's Esc, for example; this was thought to exist.

## What exists

Button mappings (controls.md, Button mappings) send pad buttons and chords to the game's virtual
pad; nothing sends a keyboard key, and the Ally's back buttons are not among the buttons a mapping
can take.

On the Ally (InputPlumber 0.84, Bazzite, 2026-12-02) the back buttons arrive as F14 and F15 from
the ASUS keyboard device, which InputPlumber's capability map (`ally_type1.yaml`) turns into
`LeftPaddle1` and `RightPaddle1`. Its Xbox Series target has no paddles; its Xbox Elite target
carries them as `BTN_TRIGGER_HAPPY5` to `8` (R4, R5, L4, L5), so Painted Wall asks InputPlumber
for the Elite target.

## Status

Built 2026-12-02: back buttons L4, R4, L5 and R5 are mappable; a button or chord can press a
keyboard key (with Ctrl or Shift) through a virtual keyboard, picked from the mapping editor's
Keyboard rows. Linux only. A remote host's stream drops both: the wire carries the virtual pad's
buttons alone.

## To build

- A mapping's output may be a keyboard key (Esc, Enter, F1, a letter, ...) as well as a pad button.
- The handheld's back buttons (the Ally's M1 and M2) are buttons a mapping can bind.
- Bound from the same mapping editor, per game, per emulator and for every game.
