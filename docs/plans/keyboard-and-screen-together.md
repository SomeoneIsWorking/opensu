---
id: 206
title: The keyboard and its screen usable at the same time
status: in-progress
created: 2026-12-03
---

# The keyboard and its screen usable at the same time

Asked 2026-12-03 (ROG Ally): screens that need the keyboard could have the keyboard and the screen usable together: with the left stick held the buttons type, released they drive the menu; this suits only the daisy wheel and the regular keyboard would need another design, not yet worked out, though it seems possible

## To build

- On a screen that depends on the keyboard (search first), the daisy wheel and the screen work at
  once: while the left stick is pushed, the buttons type as the daisy wheel; once it is released,
  the buttons go to the screen's menu (its results).
- The regular (grid) keyboard gets its own way to share the screen; its design is still open and
  is proposed to the user before it is built.

## Asked again

The player, 2026-12-15 (Fedora): search and the keyboard should be one screen, and every other
screen that needs a keyboard likewise, with picking items on the screen still working while the
keyboard is up; today it does not (the keyboard takes the buttons and the results cannot be
picked).

## Design

Reproduced 2026-12-15 on the installed build: search for "mario", A on the field brings up the
daisy wheel, and Down then A leave the focus on the field (A pastes); the result above the wheel
cannot be reached until the wheel is closed.

Daisy wheel, on every field the pad opens it on (`app::KeyboardPad`, so search, renames, the
SteamGridDB key, folder names and the rest alike):

- Left stick pushed: a petal is picked and A, B, X and Y type its characters, as before. If the
  focus had left the field, it goes back to the field first, so typing always lands there.
- Left stick released, focus on the field: D-pad Up and Down move the focus off the field onto the
  screen (search's results); Left and Right move the caret; A pastes, B closes the wheel, X
  deletes and Y types a space, as before.
- Left stick released, focus on the screen: the D-pad and A, B, X and Y are the screen's own
  buttons (A picks the result, B is the screen's Back). The wheel stays up, its hints read Move,
  Select and Back, and the field keeps its text.
- Either way LB deletes, RB types a space, LT and RT step the set, Select clears the field and
  Start is Done on the field.
- The wheel closes when its field is no longer on the screen on top (a result opened another
  screen), on B on the field, or on Done.

Regular grid (proposed, not built until the player agrees): the grid keeps the D-pad and the face
buttons; the right stick moves the screen's focus among its items and R3 picks the focused one,
the grid staying up, so typing and picking need no switch. The alternative is a switch (Select)
that hands the D-pad and face buttons to the screen while the grid dims.

## Status

The daisy wheel shares its screen on every field the pad opens it on (2026-12-15): shown on search
in a hidden run by the pad path (`/input`): Down moves the focus onto the result with the wheel
up and its hints reading Select and Back, the stick with Y types "b" into the field, LB deletes
it, and Down then A opens the result's details. The grid's way waits for the player's answer to
the proposal above.
