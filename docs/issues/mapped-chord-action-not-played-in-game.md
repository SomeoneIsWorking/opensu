---
id: 347
title: A mapping chord that performs an action does nothing in a game
status: resolved
created: 2026-12-18
---

# A mapping chord that performs an action does nothing in a game

Reported 2026-12-18 (Fedora, about the ROG Ally): with Start + Up set to Volume up in the button
mapping, pressing it in a game did not raise the volume.

Observed: the chord does nothing in the game. Expected: Start + Up raises the volume, as the
mapping card shows it.

Cause: not the chord path. Super Mario Sunshine's own level (`own:3` in `mappings.json`) held
Start + Up with an empty output, which turns the All games chord off for that game, and the game's
level wins. The card hid it: its board showed the level picked in the title tabs (All games, where
the chord reads Volume up), so nothing said the game's level turns it off.

On the Ally 2026-12-18 the game level's entry was removed through `/mapping/pick` (Remove at
`level.game`); Start + Up then raised the volume in the game (25% to 30%, the volume display shown)
and Start + Down lowered it again.

Fix: the card's per-layer panel (plan 179) shows each layer's chords under the button, so a chord
turned off for one game reads Off there.

The player had looked at the This game level before reporting and did not see the chord as off
(2026-12-18): Off read like any other value, the panel showed one level at a time, and Remove made
an override that turns a chord off as readily as it took one away.
