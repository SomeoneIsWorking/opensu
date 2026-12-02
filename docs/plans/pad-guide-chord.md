# Holding Start and Select acts as Guide

Asked for 2026-12-02 (ROG Ally, Bazzite): "My Ally breaks sometimes and for example guide button
stops working until a restart, idk if it's Bazzite or Ally, anyway can you add something like hold
start and select or something to act as guide".

Status: built 2026-12-02 (`src/gamepad/guide_stand_in.*`, fed ahead of each pad's chord gate): held together for 0.7 s, let go for a Guide tap.

## To build

- On any pad, holding Start and Select together does what Guide does, everywhere Guide works: in
  the shell and over a running game.
- Pressing either alone keeps its own meaning.

## Proof

On the Ally, with a game running: hold Start and Select, and the Guide menu opens over the game.
