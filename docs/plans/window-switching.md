---
id: 398
title: Switching between the windows of a running game
status: planned
created: 2026-12-22
---

# Switching between the windows of a running game

Asked for 2026-12-22 (Fedora): a program with more than one window needs a way to go from one to another, as Steam's
overlay has.

## Today

The stage shows the window Gamescope picks. `StageFront` names one window in `GAMESCOPECTRL_BASELAYER_WINDOW` for a
game running beside others, or for the browser; a second window of the same game cannot be chosen.
`session/window_focus` already reads the windows the stage could focus, with each one's process, from
`GAMESCOPE_FOCUSABLE_WINDOWS`.

## Design

- The guide lists the front game's windows by title when it has more than one, and picking one puts it in front.
- `StageFront` stays the only owner of what is in front: the pick holds until its window closes, then Gamescope chooses
  again. A window the game opens on its own still comes to the front, so a dialog is never missed.
