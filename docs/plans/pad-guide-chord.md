---
id: 152
title: Holding Start and Select acts as Guide
status: dropped
created: 2026-12-02
---

# Holding Start and Select acts as Guide

The Start and Select hold was removed on 2026-12-29 ([613](../issues/guide-gestures-not-as-agreed.md)).

Asked for 2026-12-02 (ROG Ally, Bazzite): the Ally sometimes breaks and its Guide button stops until a restart (Bazzite or the Ally, unclear); holding Start and Select or the like should act as Guide.

Status: built 2026-12-02 (`src/gamepad/guide_stand_in.*`, fed ahead of each pad's chord gate): held together for 0.7 s, let go for a Guide tap.

## To build

- On any pad, holding Start and Select together does what Guide does, everywhere Guide works: in
  the shell and over a running game.
- Pressing either alone keeps its own meaning.

## Proof

On the Ally, with a game running: hold Start and Select, and the Guide menu opens over the game.
