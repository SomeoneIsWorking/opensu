---
id: 514
title: Holding or double tapping Guide and the quick settings button does something of its own
status: in-progress
created: 2026-12-24
---

# Holding or double tapping Guide and the quick settings button does something of its own

Suggested 2026-12-24 (ROG Ally, after the screen-swap chord of [plan 502](tap-the-dark-screen-to-switch.md)): the two
buttons beside the screen could each do something on a hold and on a double tap.

## What the Ally reports

- Quick settings (`KEY_PROG1`): a tap is a press and release at once. Held, the chip sends the press at its own threshold
  and the release when it is let go, so a press that stays down is a hold.
- Guide (`BTN_MODE`): a tap is a press and release at once. Held, the chip sends one signal at its threshold
  (`KEY_PROG2`, down and up) and nothing on release. `gamepad::PadTranslator` ignores it today.
- Read in the kernel fork's `asus-ally-pad.c`; no kernel change is needed.

## Design

| Gesture | Shipped action |
| --- | --- |
| Hold quick settings | Swap screens |
| Double tap quick settings | Screen off |
| Hold Guide, where Guide is no chord button (the Ally) | Keyboard |
| Double tap Guide | Now playing |

- Each gesture takes any action a chord takes, or nothing, on Settings › Controls › Global chords, kept in
  `settings.json` beside the chords. `input::Shortcuts` owns the bindings as it owns the chords; there is no second table.
- A pad whose Guide does report a hold keeps the list of its chords on it ([issue 5](../issues/chord-hold-overlay.md)).
- A tap is not delayed: the first tap acts at once, and a second within 300 ms closes what the first opened and plays the
  double tap's action. A double tap set to nothing leaves two plain taps.
- They work in openSU and over a game, and never reach the game. Every button lights a dark screen first, and that press
  does nothing else, as today; Swap screens is the exception, from a dark screen too, so the handheld's own screen can be
  reached while the picture is on a TV that is off.
- The Start and Select stand-in for Guide keeps its meaning.

## Proof

On the Ally, with events sent through the pad's own codes: each of the four plays its action once, over a game and on
Home, and a single tap still opens its panel at once. Then the player's own buttons.
