---
id: 179
title: Button mapping overrides from the button, on a pad that looks like the pad
status: done
created: 2026-12-03
updated: 2026-12-23
---

# Button mapping overrides from the button, on a pad that looks like the pad

Asked 2026-12-03 (ROG Ally): unsure how mapping overrides should work: perhaps pick a button, show its binding, then offer to add an override; the pad drawing could be better and look like a pad, show an Ally when mapping one, and the Ally's back buttons are M1 and M2, not L4 and R4

## Status

The M1 and M2 names are built (an Ally's card shows M2 on the left and M1 on the right, as iFixit's parts and InputPlumber's
Ally driver place them). The per-button panel with layers is built (2026-12-18): the level tabs are gone and the card's
right panel holds the focused button at every level, the most specific first, each under its own
heading: what it sends there, each chord it is in there, and Chord. Each row says Set here, Turned
off here, or where it is inherited from; a row's pick acts at its level, and a chord's picker has
Off (an override of its own) apart from Remove override. The board shows what each button does in
the end; the strip no longer lists chords (Steam Input, gyro speed and a Clear per level). The
d-pad and the face buttons move as diamonds. Shown in a hidden run on Fedora 2026-12-18: Start's
panel made Start + Up from All games' Chord row, and Up's panel listed it under All games as Set
here. The pad drawn as a gamepad of its own shape and an Ally drawn as an Ally are still asked.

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
- Asked 2026-12-18 (Fedora): the every-game card's title named a level ("Controls · every game")
  while the card holds levels of its own. It is titled after its Settings row, Button mapping; the
  level edited shows in its tabs and note. Built the same day.
- Asked 2026-12-18 (Fedora, looking at the Ally over Super Mario Sunshine): the card is cramped;
  the strip cuts a chord chip in half beside Steam Input and Clear, while the panel already lists
  every chord under its buttons.
- Asked 2026-12-18: moving between buttons is hard; from Left on the d-pad, Up does not reach Up.
  The d-pad and the face buttons should move as the diamonds they are.
- Asked 2026-12-18: the layers belong in the right panel, not as tabs beside the title. The
  focused button's panel shows it per layer (every game, its system, its emulator, this game):
  what the button sends and its chords at each, so a layer is overridden or a chord turned off
  there from the panel.
- Asked 2026-12-18: with the layers in the panel, a chord turned off for one game reads plainly as
  that game's. Taking a layer's override away and overriding to do nothing are two different
  choices: turning a chord off (or a button to nothing) is an override of its own at that layer,
  and removing the override lets the layer under it apply again.

## The pad drawn as a pad (2026-12-23)

The board draws a gamepad of its own outline, wells under the d-pad, the face buttons and the sticks
(`assets/pad-board/gamepad.svg`), and on an Ally a handheld: a screen between the grips, the left
stick over the d-pad, the right one under the face buttons, M2 and M1 at the grips' feet
(`handheld.svg`, `ui::MappingPad`). The chips stand where those buttons are, so moving between them
follows the pad in hand. `mapping_page` covers both boards.

## The Ally's board on the Ally (2026-12-23)

A hidden run on the Ally draws the handheld: the screen between the grips, the left stick over the
d-pad, the right one under the face buttons, M2 and M1 at the grips' feet and named so. It is light
in a light theme.
