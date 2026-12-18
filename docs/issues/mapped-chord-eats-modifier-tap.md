---
id: 346
title: A mapped chord's held button no longer reaches the game on a tap
status: resolved
created: 2026-12-18
---

# A mapped chord's held button no longer reaches the game on a tap

Reported 2026-12-18 (Fedora), seen a few days earlier: with a button mapping chord such as
Start + Up (a game chord, not a global chord), tapping Start alone in the game did nothing.

Observed: a tap of the chord's held button does not reach the game. Expected: the held button
still works on its own; tapped and released without its partner, the game gets it.

Cause: `gamepad/pad_translator` `PadTranslator::tap` wrote a held-back modifier's tap as a press
and a release in back-to-back reports, so a game reading the pad's state once a frame (XInput under
Proton, most emulators) never saw it down.

Fix: the tap's press stays down for as long as the player held the button (`tapEnds`), and the pad
reader wakes to let it go (`endTap`); a second tap first lets the first go. Covered by
`pad_translator_test`; a tap in a game is for the player to try on the device.

The fix wrote the tap's release with no `SYN_REPORT` after it, so the kernel held it and a game saw
the button let go only at the pad's next report; `pads_test` failed on it ("an L2 tap with no chord
reaches the game on its release"). `PadTranslator::endTap` now closes its release in a report of
its own.
