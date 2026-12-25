---
id: 398
title: Switching between the windows of a running game
status: done
created: 2026-12-22
---

# Switching between the windows of a running game

Asked for 2026-12-22 (Fedora): a program with more than one window needs a way to go from one to another, as Steam's
overlay has.

## Before

The stage showed the window Gamescope picks. `StageFront` named one window in `GAMESCOPECTRL_BASELAYER_WINDOW` for a
game running beside others, or for the browser; a second window of the same game could not be chosen.
`session/window_focus` already read the windows the stage could focus, with each one's process, from
`GAMESCOPE_FOCUSABLE_WINDOWS`.

## Design

- The guide lists the front game's windows by title when it has more than one, and picking one puts it in front.
- `StageFront` stays the only owner of what is in front: the pick holds until its window closes, then Gamescope chooses
  again. A window the game opens on its own still comes to the front, so a dialog is never missed.

## Progress

- Built 2026-12-22. Guide › Windows (`GuideMenuController`) shows over
  a game here with more than one window and lists what `StageFront::windows` answers; picking one
  calls `StageFront::pick` and goes back to the game.
- `session::WindowPicks` keeps one pick for each running game. A window the game opens after the
  pick sets it aside while it shows: nothing is held then, so Gamescope puts the new window in
  front as it does without a pick, and the pick holds again when it closes. Among several games the
  first window of the game in front, the newest in Gamescope's order, is named instead.
- The fork's `gamescope_windows` version 3 sends each focusable window's title in UTF-8, an X11 one's from `get_win_title`
  and a Wayland one's from its toplevel; `session::GamescopeWindows` keeps them.
- A Wayland (xdg) window is picked by its id with the top bit set, which the fork's
  `pick_primary_focus_and_override` compares as it does an X id.
- Seen 2026-12-23 on a hidden run's stage, with a program of two windows, once on X11 and once on Wayland: each pick
  brings its window and the keyboard to the front, a dialog opened over a pick shows within a second or two, and
  closing it brings the pick back.
- Seen 2026-12-25 on a hidden run's stage with a program of two windows, on Wayland and on X11: Guide > Windows names both by
  their titles ("Erstes Fenster äöü", "日本語の窓"), where the build before said "Window 1" and "Window 2" for Wayland ones, and
  picks them by title; the program closed and started again on the same stage, and Shift+Tab over it opened the Guide once.
