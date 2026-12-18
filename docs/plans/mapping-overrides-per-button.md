---
id: 179
title: Button mapping overrides from the button, on a pad that looks like the pad
status: in-progress
created: 2026-12-03
---

# Button mapping overrides from the button, on a pad that looks like the pad

Asked 2026-12-03 (ROG Ally): unsure how mapping overrides should work: perhaps pick a button, show its binding, then offer to add an override; the pad drawing could be better and look like a pad, show an Ally when mapping one, and the Ally's back buttons are M1 and M2, not L4 and R4

## Status

The M1 and M2 names are built (an Ally's card shows M2 on the left and M1 on the right, as iFixit's parts and InputPlumber's
Ally driver place them). The rest is
asked.

## Asked for

- Picking a button on the mapping page shows its binding, with an option there to add an override
  for this game.
- The pad drawn on the mapping page looks like a gamepad.
- Mapping an Ally shows an Ally.
- The Ally's back buttons are named M1 and M2, not L4 and R4.

## Per-button panel with layers (asked 2026-12-18)

Asked 2026-12-18 (Fedora): on the controller page, highlighting a button opens a panel at the right
listing everything bound to that button, its chords included. From there the player can override
the button for a layer (global, system, emulator, game) and can turn off one of its chords for a
layer.

- Focus on a button of the drawn pad fills the right-side panel with that button's binding and each
  chord that uses it, at the layer shown and where each comes from.
- An override for a layer is made from the panel.
- A chord can be disabled at a layer, leaving it on at the others.
- Added 2026-12-18: a chord can also be made from the button. Picking a button opens its bindings
  menu; picking Chord there asks the player to press the partner button, and the chord is bound for
  the layer shown.
- These chords are button mappings: they apply to games and follow the layers. They are not the
  global chords of [plan 342](ally-chord-button.md).
