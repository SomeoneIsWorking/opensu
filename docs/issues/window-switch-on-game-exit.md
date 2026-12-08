---
id: 161
title: A window switch shows when a game exits
status: open
created: 2026-12-02
updated: 2026-12-03
---

# A window switch shows when a game exits

Reported 2026-12-02 (ROG Ally): why does a window switch show when a game exits, when games run
embedded in Painted Wall's Gamescope?.

## Findings (2026-12-02, Ally, 5e39c9cf + local changes)

- The game is embedded: Spyro's `spyro_port` runs with `WAYLAND_DISPLAY=gamescope-0`, `DISPLAY=:2`,
  inside Painted Wall's nested Gamescope.
- Closing it (`/game/close`): the log has `finished` at .908, `focus on 0x160002f: another window`
  at .915 and `focus on 0xc0002f: Painted Wall` at .978. KDE screenshots every ~0.4 s show one
  black frame between the game and Home.
- Painted Wall's own frames (`/record` at 30 fps) go from transparent straight to Home in one
  frame, so the black is in Gamescope's composite between the game's window going and Painted
  Wall's taking focus, not in what Painted Wall draws.

## Next

Capture the nested Gamescope's composite at frame rate across a close (and a quit from the game's
own menu) to see what the player sees as the switch, then trace Gamescope's focus change.

2026-12-03 (ROG Ally): asked again, why does a window switch show when a game exits, when games
run embedded in Painted Wall's Gamescope? and "You also didn't answer this".

2026-12-03 (ROG Ally), on the answer that the switch is the game's window closing and Painted
Wall's taking focus back: "I was hoping for something like Painted Wall hosting the game window
inside it so Painted Wall is always at the top of the window hierarchy without switching." The fix
asked for is `plans/painted-wall-hosts-game-view.md`.
