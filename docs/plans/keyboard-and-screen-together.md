---
id: 206
title: The keyboard and its screen usable at the same time
status: done
created: 2026-12-03
---

# The keyboard and its screen usable at the same time

Asked 2026-12-03 (ROG Ally): screens that need the keyboard could have the keyboard and the screen usable together: with the left stick held the buttons type, released they drive the menu; this suits only the daisy wheel and the regular keyboard would need another design, not yet worked out, though it seems possible

## To build

- On a screen that depends on the keyboard (search first), the daisy wheel and the screen work at
  once: while the left stick is pushed, the buttons type as the daisy wheel; once it is released,
  the buttons go to the screen's menu (its results).
- The regular (grid) keyboard does not share: while it is up it has the controller to itself, and
  the screen behind takes input again once it closes.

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

Regular grid: no sharing. The player answered the proposal on 2026-12-16 (Fedora): the grid keeps
every pad button while it is open and the screen behind gets nothing until it closes; only the
daisy wheel shares. The right-stick and Select-switch proposals are dropped.

## Status

The daisy wheel shares its screen on every field the pad opens it on (2026-12-15): shown on search
in a hidden run by the pad path (`/input`): Down moves the focus onto the result with the wheel
up and its hints reading Select and Back, the stick with Y types "b" into the field, LB deletes
it, and Down then A opens the result's details.

The grid keeps the pad (2026-12-16, `keyboard_pad_test` theGridKeepsThePad): on search in a hidden
run, with the grid up Down moved its key cursor and A typed "a" into the field, the focus staying on
the field and the results untouched; Start (Done) closed it and Down then moved through the results.

The other keyboard screens (2026-12-16, hidden runs by `/input`, no code change needed): the folder
chooser (Settings › Install folders › Default install folder) with the wheel up on Path, Down
moved onto Use this folder and Let each store choose, its hints turning to Select and Back, and A
picked it, closing the chooser and the wheel; an entry card (Settings › Profiles › Name, likewise
a new folder's name, the SteamGridDB key and polkit's password) holds only its field, so Down
leaves the focus there and the wheel types on. Not walked: online play's reply-code field, which
needs a live session with a friend; it is the same `KeyboardPad` path beside a Close button.
