---
id: 492
title: The mouse wheel as a button mapping
status: done
created: 2026-12-23
updated: 2026-12-25
---

# The mouse wheel as a button mapping

Wanted by the player for Hello Neighbor's Toy Box mod on the ROG Ally (2026-12-23), whose gadgets change with the mouse
wheel: every action of the mod is to have a button.

## Design

- The picker's Mouse tab has Wheel up and Wheel down beside the clicks, for a button or a chord, at every level of the
  mapping. A press turns the wheel one notch; holding it turns no more.
- It goes the way the clicks go: into the game's Gamescope here (`PadMouse`, `GameMouse::turn`), and with the rest of
  the player's controls to the host over remote play.

## State

- 2026-12-23: built, proven by tests of the mapping and of the notches sent.

- 2026-12-25: shown in hidden runs with a kernel test pad: buttons mapped to the wheel turn it in an SDL game here and in
  one streamed from a host. SDL 3.4 drops the first notch an X11 window gets, from any mouse, since it only then learns
  where the wheel stands.
