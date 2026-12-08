---
id: 98
title: Remote Spider-Man: RT does not swing
status: open
created: 2026-11-26
updated: 2026-11-26
---

# Remote Spider-Man: RT does not swing

Status: open, unverified since the seat fix.

Reported by the player (2026-11-25, streaming from fedora to the Ally): in Spider-Man the
controller worked but seemed mapped as a keyboard, since A did not jump; only
some buttons worked, and jumping and swinging did not; after the first fix: "Now jump works but I
can't swing using RT, I checked if RT is broken but openSU -> Devices shows it being pressed"; and
"it feels like RS right is stronger than RS left (camera rotate)".

## Known

- Jump (A) was fixed by `19f6fa52` (the guest sits at the first free pad, which a one-player game
  reads). The stick asymmetry is what calibration (`c1f05a88`, `4afa9218`) and `2ad27d75` (the host
  reads the sticks hall-corrected) address.
- The swing test that compared the trigger reaching 208 against 255 on the host was inconclusive:
  the player was playing at the same time and Spider-Man stayed on the ground.

## Next

Record fedora's virtual pad (`evtest` on the guest seat's event node) while the Ally holds RT fully
and turns RS both ways: RZ must reach 255 and RX both ends. Then a swing in Spider-Man, seen on
`/remote/frame.png`.
