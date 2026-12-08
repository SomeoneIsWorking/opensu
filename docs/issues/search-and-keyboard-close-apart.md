---
id: 205
title: Search and the on-screen keyboard close apart; the d-pad acts as the left stick in the daisy wheel
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# Search and the on-screen keyboard close apart; the d-pad acts as the left stick in the daisy wheel

Reported 2026-12-03 (ROG Ally, 70bb286f), a photo of the search card open with the daisy wheel
under it: "Keyboard and search being separate entities causes an issue where you open search but
then it opens search and keyboard and you can close the keyboard while having search still open,
also in daisy, dpad weirdly acts as left stick"

## Observed

- Opening search opens the search card and the on-screen keyboard as two things; B closes the
  keyboard and leaves the search card open with nothing to type with.
- In the daisy wheel the d-pad picks petals as the left stick does.

## Expected

- Search and its keyboard are one: closing one closes the other, or the keyboard cannot be closed
  away from the card it types into.
- The d-pad does not act as the left stick in the daisy wheel.

## Cause

- `src/gamepad/pad_translator.cpp:PadTranslator::hatControls` marked a hat d-pad's directions as
  the left stick's (`Event::stick`), so the wheel took them as petals. The Ally's pad has a hat.
  Remote play lost them too: `RemoteInput` keeps stick directions apart and drops them when the
  pad's axes are sent.
- `src/app/keyboard_pad.cpp`: B closed the keyboard alone; nothing told the search card.

## Fix

- Hat directions are d-pad directions.
- B closing the keyboard on a field calls `KeyboardPad::onDismissed`; `SearchController` closes
  the card when its field was the one. Done (Start) still goes to the results.

Shown 2026-12-03 on the Ally through its own pad device: the hat held right picks no petal, and
one B on the empty search closes the keyboard and the card together.
