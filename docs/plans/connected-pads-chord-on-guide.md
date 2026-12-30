---
id: 657
title: A controller connected to the Ally plays the global chords on its Guide
status: in-progress
created: 2026-12-30
---

# A controller connected to the Ally plays the global chords on its Guide

Asked 2026-12-30 (the Ally on a TV with an Xbox controller): Guide stopped being the chord button on the Ally because of
that machine's own Guide ([342](ally-chord-button.md)), but an Xbox controller's Guide holds as it should and can be it there.

## Design

`input::Shortcuts`: the shipped chords on quick settings start from Guide too. The Ally's own Guide reports a press and a
release at once, so it never holds one and stays a tap. Each is listed on Global chords and can be removed there; another
pick in Chords moves the shipped chords to that button alone.

## Progress

- Built 2026-12-30, `shortcuts_test`. Not yet tried with an Xbox controller.
