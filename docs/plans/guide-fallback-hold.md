---
id: 345
title: Select + Start held opens the Guide menu; the global chords are the pad's alone
status: dropped
created: 2026-12-18
---

# Select + Start held opens the Guide menu; the global chords are the pad's alone

The Start and Select hold was removed on 2026-12-29 ([613](../issues/guide-gestures-not-as-agreed.md)).

Asked 2026-12-18 (Fedora), after seeing the Chord button picker drawn with keyboard keys: the
keyboard needs no global chords, since Shift+Tab already is its Guide. The controller's Guide
button is not remapped: it opens the Guide menu. Global chords and the Guide menu are independent;
Guide is only the chord button by default ([plan 342](ally-chord-button.md)). As a fallback for a
pad whose Guide cannot be used, holding Select + Start opens the Guide menu.

- Holding Select and Start together opens the Guide menu on any pad, in the menus and over a game,
  without reaching the game.
- The controller's Guide button always opens the Guide menu; no mapping takes it.
- Global chords are pad chords only: the Global chords page shows the pad's glyphs, whatever input
  was used last, and offers no keyboard keys.
- Added 2026-12-18: the keyboard's Guide key, Shift+Tab, can be set to another key, as the pad's
  chord button can be picked.

## Status

Built 2026-12-18. The Select + Start stand-in (`gamepad::GuideStandIn`) was fed only while a game
openSU holds the pads; `PadTranslator` now feeds it to openSU's controls in every claim, while a
program reading the pad whole still gets Select and Start as they are. The mapping card draws its
buttons as the pad's glyphs whatever device was used last (`ButtonGlyphPainter`'s pad-only mode);
only its hints follow the device. Guide was already refused as a mapping source (`ButtonMap`), and
the keyboard's Guide key is already set on Settings › Controls › Shortcuts (Guide's keys).
Covered by `pad_translator_test`; the hold on a real pad is for the player to try.
