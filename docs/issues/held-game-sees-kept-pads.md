---
id: 369
title: A held game sees Isolated Steam's idle kept pads
status: open
created: 2026-12-19
updated: 2026-12-19
---

# A held game sees Isolated Steam's idle kept pads

Seen 2026-12-19 on the Ally (opensu-os, opensu-pads serving the Ally's pad, Steam mode Isolated):
X-Men Legends II (the native xmen2 AppImage) found no controller for Player 1. With only the
Ally's pad connected, a game openSU holds must see one openSU pad, not five.

## What happens

- The game's process held five Xbox 360 nodes (045e:028e): `event15`, the service pad "openSU pad"
  (phys `opensu/pads/event6`, the Ally's pad), and `event17`-`event20`, the four "opensu virtual
  pad" kept pads `IntegrationSwitch` keeps for Isolated Steam's sandbox (`steam::isolatedPadSlots`).
- x2native listed pads 0-4 as "Xbox 360 Controller" 045e/028e and published `host pads -1,-1,-1,-1`:
  no player got a pad.
- `EvdevPads::hold` lets the kept pads' id through `SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT`, and
  the kept pads, the service pads and the shell's made pads all take the same first free Xbox id,
  so the filter cannot tell the idle kept pads from the pad the player holds.

## Decision

The kept pads are Isolated Steam's sandbox's alone. They take an Xbox id no other pad here carries,
and a game is told to see that id only when it is a Steam launch, which reads the kept pads; the
controllers here drive kept pads only for such a launch. Every other game sees the service pads and
the shell's made pads, one per controller.
