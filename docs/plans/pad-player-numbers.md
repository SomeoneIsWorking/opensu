---
id: 350
title: Pads' player numbers arranged by openSU, not by connection order
status: done
state_items: S003
created: 2026-12-18
updated: 2026-12-25
---

# Pads' player numbers arranged by openSU, not by connection order

Asked 2026-12-18 (Ally), seeing the Clutch light player 3 because two Joy-Cons happened to connect
first: the player numbering should be arranged differently from what the pads get now.

Now: hid-nintendo gives each Switch-protocol pad the lowest free player number as it connects, and
lights that many LEDs; openSU's own order of controllers is separate.

The player also wants a way to reorder the pads in openSU, so the numbers are theirs to set.

To settle with the player before building: which arrangement they want (for example, the Ally's
own pad left out and the first external pad player 1, numbers kept per pad across reconnects, or
the order picked in openSU), and whether the light should follow openSU's number.

## Built (2026-12-23)

The player had no answer to give before building, so the arrangement is: the order the player set
comes first, any other pad follows as it connects, and a handheld's own controls stand last. Devices
› Controllers has Make it player N under every pad but the first; it is kept per pad across
reconnects (`padOrder`, `gamepad::PadOrder`). A running game sees a new order at its next start.

The light on the pad stays the kernel's number: its LEDs are writable by root only. `pad_order`,
`pads`, `settings` and `devices_controller` cover it.

2026-12-25, a hidden run with two kernel test pads: Make it player 1 under the second one puts it before the first in the
next game's order of pads.

2026-12-30: whichever pad starts a game is its player 1, and a new order reaches the running game
(issue 651).
