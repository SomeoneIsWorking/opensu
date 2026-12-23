---
id: 342
title: No Guide chords on the Ally; the global chord button is the player's choice
status: done
created: 2026-12-18
---

# No Guide chords on the Ally; the global chord button is the player's choice

Asked 2026-12-18 (Fedora, about the Ally): stop chasing a held Guide on the Ally and turn its Guide
chords off, done so that the button global chords start from can be chosen instead of Guide.

The Ally's Guide (the left button beside the screen) reports one press and no release, and its MCU
does not report a hold ([issue 335](../issues/volume-keys-guide-hold-lost.md), opensu-os plan 25),
so Guide chords and a long Guide press cannot work there. That work is dropped.

## Global chords and mapped chords

Global chords are the system's chords (Guide menu, quick menu, keyboard, volume): always active,
whatever game or layer. Chords made in button mapping ([plan 179](mapping-overrides-per-button.md))
are separate: they apply to games and follow the layers. The chord button chosen here is for global
chords only.

## To build

- On the Ally, Guide is not a chord modifier: a press is a Guide tap, nothing else.
- Global chords (the shipped Guide + A, Guide + X and the rest) start from one chord button the
  player picks in Guide chords; Guide where the pad reports a hold, another button (Start + Select's
  stand-in, a back button) where it does not.
- The chord-hold list ([issue 5](../issues/chord-hold-overlay.md)) and the chord gate follow the
  chosen button.

## Proof

On the Ally, a game in front: Guide opens the Guide menu at once; the chosen chord button plus a
partner plays the chord; holding it shows its chord list.

## Status

Since plan [514](guide-and-quick-settings-gestures.md) the Ally's own chord button is quick settings, not none.

Built 2026-12-18. The Guide long press's latch is gone from `gamepad/pad_translator` (the Ally's
long press does nothing). `input::Shortcuts` starts the shipped chords from the chord button
(`chordButton`: the player's pick, else Guide, or none on a ROG Ally), and `setChordButton` moves
the chords on the old one, refusing a clash. Settings › Controls › Global chords (the page Guide
chords was) has a Chords chip on its strip that picks it from Guide, Select, Start, L3, R3, the
back buttons or Nothing, kept as `shortcuts.chordButton` in `settings.json`.

Shown on the Ally 2026-12-18 in openSU's session: Global chords opens with Chords · None, its
picker on Nothing with Guide, Select, Start, L3, R3, M2 and M1 offered. Guide's tap and a chord on
a picked button are for the player to try on the device; the chord rule itself is unchanged and
tested (`shortcuts_test`, `chord_gate_test`).
