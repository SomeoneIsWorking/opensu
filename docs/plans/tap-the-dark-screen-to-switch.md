---
id: 502
title: A chord moves the picture between the handheld and the TV
status: in-progress
created: 2026-12-23
---

# A chord moves the picture between the handheld and the TV

Asked 2026-12-23 (Ally on a TV): while the picture shows only on the TV, a tap on the handheld's own screen should show
something there, such as an offer to switch to it, with an equally easy way back to the TV. The user has needed this a
few times and leaves the form open.

Simplified by the user the same day, after tapping the dark screen did nothing (issue 501): one chord swaps the screens,
and any button brings back a screen that is off.

## Design

- One controller chord, Guide + Right, moves openSU and its game between the built-in screen and the TV, and the same
  chord moves it back. It works over a game and in openSU, in openSU's own session.
- It is an ordinary shortcut (`Action`), so it can be changed in Settings like the others, and it is listed there and in
  `docs/guide/controls.md`.
- Its easier ways in on the Ally are a held Guide, or quick settings + Right ([plan 514](guide-and-quick-settings-gestures.md)).
- The ROG Ally's Guide starts no chords (plan 342); Start and Select held, which stand in for Guide, and Right swap the
  screens there too.
- A swap lights the screen it moves to when the screens are off.
- With no second screen connected it says so.
- Any button lights a screen that is off (`ScreenOff`), as it does already.
- Gamescope drives one screen at a time; its `GAMESCOPE_DISPLAY_FORCE_INTERNAL` atom moves the picture while it runs.
  The sound follows the screen, as it does when the TV is plugged in.

## Progress

Seen 2026-12-24 on the Ally with 0.7.2-766, the chord sent as Guide + Right: the TV went dark and the built-in screen lit
within a second, and back again; a game-like stream's sound moved with it. openSU's own sound came 10 s late
([516](../issues/sound-lags-a-screen-swap.md), fixed). Left: Start and Select held with Right on the real buttons.
