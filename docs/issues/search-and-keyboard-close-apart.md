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

Not traced yet.
