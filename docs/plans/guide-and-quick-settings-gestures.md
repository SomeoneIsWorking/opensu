---
id: 514
title: Quick settings is the Ally's chord button, and Guide's hold and both buttons' double taps do something of their own
status: in-progress
created: 2026-12-24
---

# Quick settings is the Ally's chord button, and holds and double taps have actions

Suggested 2026-12-24 (ROG Ally, after the screen-swap chord of [plan 502](tap-the-dark-screen-to-switch.md)): the two
buttons beside the screen could each do something on a hold and on a double tap.

Settled the same day by the user: since the quick settings button reports its release, it is the Ally's chord button.

## What the Ally reports

- Quick settings (`KEY_PROG1`): a tap is a press and release at once. Held, the chip sends the press at its own threshold
  and the release when it is let go.
- Guide (`BTN_MODE`): a tap is a press and release at once. Held, the chip sends one signal at its threshold
  (`KEY_PROG2`, down and up) and nothing on release, so it can be a gesture and no chord button.
  `gamepad::PadTranslator` ignores it today.
- Read in the kernel fork's `asus-ally-pad.c`, not yet seen from the real buttons; no kernel change is needed.

## Design

- `Button::QuickMenu` is one of the chord buttons to choose from and the ROG Ally's own (`machineChordButton`), so the
  shipped chords start from it there: quick settings + Right swaps the screens, + Up and Down is the volume. A tap still
  opens the quick settings. A pick the player made stays.
- Its press is already a hold, so the list of its chords shows at once and goes when it is let go. A button pressed before
  the chip's threshold reaches the game as usual; that limit is the chip's.
- Three gestures take any action a chord takes, or nothing:

| Gesture | Shipped action |
| --- | --- |
| Hold Guide, on a pad that reports it as one signal (the Ally) | Swap screens |
| Double tap Guide | Now playing |
| Double tap quick settings | Screen off |

- They are set on Settings › Controls › Global chords and kept in `settings.json` beside the chords. `input::Shortcuts`
  owns them as it owns the chords; there is no second table.
- A pad whose Guide reports a hold keeps the list of its chords on it ([issue 5](../issues/chord-hold-overlay.md)).
- A tap is not delayed: the first tap acts at once, and a second within 300 ms closes what the first opened and plays the
  double tap's action. A double tap set to nothing leaves two plain taps.
- They work in openSU and over a game, and never reach the game. A press that lights a dark screen does nothing else, as
  today, except Swap screens, which works from the dark, so the handheld's own screen can be reached while the picture is
  on a TV out of sight.
- The Start and Select stand-in for Guide keeps its meaning.

## Proof

On the Ally, with events sent through the pad's own codes: the chord list and a chord on quick settings, and each gesture
once, over a game and on Home; a single tap still opens its panel at once. Then the player's own buttons.
