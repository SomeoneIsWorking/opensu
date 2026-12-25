---
id: 98
title: Remote Spider-Man: RT does not swing
status: open
created: 2026-11-26
updated: 2026-12-25
---

# Remote Spider-Man: RT does not swing

Reported by the player (2026-11-25, streaming from fedora to the Ally): in Spider-Man the pad worked
but seemed mapped as a keyboard; only some buttons worked, and A did not jump or swing. After the
first fix jumping worked, but RT did not swing, though openSU's Devices showed RT pressed; and the
right stick turned the camera harder to the right than to the left.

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

2026-12-25, two paired openSUs in hidden runs: a full right trigger on the guest reaches the host's game as 32767, the
end of its travel, and lets go to 0. Left: Spider-Man itself, played by hand.
