# Painted Wall hosts the game's view

Asked 2026-12-03 (ROG Ally), answering "game's window closing and Painted Wall's window taking focus
back" (`issues/window-switch-on-game-exit.md`): "I was hoping for something like Painted Wall hosting
the game window inside it so Painted Wall is always at the top of the window hierarchy without
switching. We can make Painted Wall host a gamescope view inside it instead of gamescope hosting
Painted Wall"

## Status

Chosen 2026-12-03 (ROG Ally) over drawing Home before the game's window goes: "build your design
where Painted Wall hosts the Gamescope view" "try this". Being built.

## Asked for

- Painted Wall stays the top window the whole time a game runs; starting, leaving or ending a game
  is no window switch.
- The game's picture is a view inside Painted Wall's window, from a Gamescope that Painted Wall
  hosts, instead of Painted Wall running as a client inside Gamescope as today.
