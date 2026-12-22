---
id: 249
title: The hover sound is too loud
status: open
created: 2026-12-08
updated: 2026-12-22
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
