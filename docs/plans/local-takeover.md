---
id: 283
title: Take over a game a guest started, here and from another device
status: planned
created: 2026-12-15
---

# Take over a game a guest started, here and from another device

Requested 2026-12-15 (Fedora): the player tried to take over, on the host itself, a game a remote
guest had started there. The only choice offered was Kick for the remote player, and kicking closed
the game. Both directions are wanted: a remote takeover (another device continues the game) and a
local takeover (the host's own player continues it at the host).

## What happens today

- A game started for a guest closes when its last guest leaves, and Kick is a leave
  (`docs/plans/remote-play-together.md`, Limits), so kicking the only guest ends the game.
- Continue here moves a seat between devices only when the profiles are linked
  (`docs/plans/remote-play-together.md`, Handoff); the host's own player has no way in.

## Design

To be written after the code path is read (`app::RemotePlay`, Guide › Players, the seat model).
