---
id: 249
title: The hover sound is too loud
status: resolved
created: 2026-12-08
updated: 2026-12-23
---

# The hover sound is too loud

The player, 2026-12-08 (device not stated): the hover sound should be softer.

Expected: the sound played when focus or the pointer moves onto an item is quieter than it is now,
relative to the other interface sounds.

The hover sound is the `navigation` cue (focus moves, a press). Fix: its category in
`tools/sounds/score.py` goes from -29 to -35 LUFS (half the loudness), and every generated set's
`navigation.ogg` (marimba, glass, pluck, channels) is regenerated; iiSU's own sounds are its files.
Status: fixed in code (dabcbca56); to be heard by the player on a build since 2026-12-08, moving
focus on Home at the volume they play at.

## Proof (2026-12-23)

The shipped files measured with ffmpeg's `volumedetect`, the cue before dabcbca56 against now: glass
-21.5 to -27.5 dB, marimba -21.2 to -27.1 dB, pluck -21.1 to -27.2 dB, while the `enter` cue stays
near -20.8 dB. Moving focus is about 6 dB under choosing, where both were alike before.
