---
id: 159
title: Button mapping shows no back buttons and cannot bind a key
status: resolved
created: 2026-12-02
updated: 2026-12-03
---

# Button mapping shows no back buttons and cannot bind a key

Reported 2026-12-02 (ROG Ally): button mapping does not show the back buttons and cannot
bind to the keyboard, so Esc cannot be bound here.

Status: fixed 2026-12-03 (see the cause below).

2026-12-03 (ROG Ally, photo of the mapping card with L4, L5, R4, R5 and R5 set to "F1 key"): "And
back buttons don't work and Ally has 2 back buttons not 4 so idk why you didn't adjust to Ally".
Reopened: the card shows four back buttons on a pad with two, and a binding on them does nothing.

Cause (2026-12-03): InputPlumber's Ally map (`capability_maps/ally_type1.yaml`) presents the two
back buttons as LeftPaddle1 and RightPaddle1 (L4 and R4); the card listed L5 and R5 as well, and
the R5 binding in the photo is a button the Ally does not have. Fixed: on a ROG Ally the card lists
L4 and R4 only (`gamepad::allyBackButtons`, chosen by `device::rogAlly`). 2026-12-03: named M1
and M2 there, as ASUS names them (plans/mapping-overrides-per-button.md): M2 the left (L4) and
M1 the right (R4), per iFixit's "Right Macro (M1)" part and InputPlumber's `btn_m1` remap to its
right paddle.
