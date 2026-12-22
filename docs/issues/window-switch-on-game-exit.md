---
id: 161
title: A window switch shows when a game exits
status: resolved
created: 2026-12-02
updated: 2026-12-22
---

# A window switch shows when a game exits

Reported 2026-12-02 (ROG Ally): a window switch shows when a game exits, though games should run
embedded inside openSU's Gamescope.

## Findings (2026-12-02, Ally, 5e39c9cf + local changes)

- The game is embedded: Spyro's `spyro_port` runs with `WAYLAND_DISPLAY=gamescope-0`, `DISPLAY=:2`,
  inside openSU's nested Gamescope.
- Closing it (`/game/close`): the log has `finished` at .908, `focus on 0x160002f: another window`
  at .915 and `focus on 0xc0002f: openSU` at .978. KDE screenshots every ~0.4 s show one
  black frame between the game and Home.
- openSU's own frames (`/record` at 30 fps) go from transparent straight to Home in one
  frame, so the black is in Gamescope's composite between the game's window going and openSU's
  taking focus, not in what openSU draws.

## Next

Capture the nested Gamescope's composite at frame rate across a close (and a quit from the game's
own menu) to see what the player sees as the switch, then trace Gamescope's focus change.

2026-12-03 (ROG Ally): asked again, why a window switch shows when a game exits, if games run embedded in openSU's Gamescope and noting it had not been answered.

2026-12-03 (ROG Ally), on the answer that the switch is the game's window closing and openSU's
taking focus back: hoping openSU would host the game's window inside its own, staying on top without any switch. The fix
asked for is `plans/opensu-hosts-game-view.md`.

## Resolved (2026-12-03)

Cause: the game's window and openSU's were two clients of one Gamescope, so a game that ended handed
the focus back, with a black frame between. Every game now runs on a headless stage whose picture
openSU draws in its own window (7a6fa62f5, plan
[opensu-hosts-game-view](../plans/opensu-hosts-game-view.md)). Shown on the Ally with Tomba!: Close
game shows Home with no switch.
