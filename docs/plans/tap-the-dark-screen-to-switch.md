---
id: 502
title: Tap the handheld's dark screen to bring the picture back from the TV
status: planned
created: 2026-12-23
---

# Tap the handheld's dark screen to bring the picture back from the TV

Asked 2026-12-23 (Ally on a TV): while the picture shows only on the TV, a tap on the handheld's own screen should show
something there, such as an offer to switch to it, with an equally easy way back to the TV. The user has needed this a
few times and leaves the form open.

## Design

1. While openSU shows on another screen, a tap on the built-in one lights it with a small card: the screen in use by
   name, **Play here** and **Stay on the TV**. It goes dark again after ten seconds untouched. The TV's picture and the
   game go on meanwhile.
2. Play here moves openSU and its game to the built-in screen (`choose-the-screen.md`, plan 115).
3. The way back: while the TV is still connected, the quick menu's first row and a card shown for a few seconds after
   the switch say **Back to the TV**, one press each. The same tap card is on the built-in screen again afterwards.
4. The switch works in openSU's own session, which plan 115 does not cover yet.

## What Gamescope gives

- It drives one screen at a time, so the built-in one cannot show a card while the TV shows the game. The tap (two taps,
  against a hand on the glass) therefore moves the picture itself, with the card over it: **Stay here**, **Back to the
  TV**. Unanswered for ten seconds, it goes back.
- Its `GAMESCOPE_DISPLAY_FORCE_INTERNAL` atom moves the picture to the built-in screen and back while it runs.

## Order

1. Devices › Display and the quick menu switch the screen in openSU's own session through that atom. Useful without
   any touch.
2. The taps, once issue 501 says whether the panel reports a finger while it is off.
