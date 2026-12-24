---
id: 537
title: Valve's Steam client without steamwebhelper, as another way to run Steam games
status: planned
created: 2026-12-25
---

Asked on 2026-12-25, after issue 536: if games that need the real Steam client are such a problem, add another Steam
choice that is only Steam, without `steamwebhelper`, which struggles under Wine.

## Design

- The real client answers the game, so its copy protection is satisfied and nothing is imitated. It runs beside the game
  under the same Wine, so it serves Linux, Android and macOS alike.
- No web pages: openSU is the interface, and the sign-in is the one the player already gave.
- To settle first: whether Valve's `steamclient` in a small host program is enough, or `steam.exe` itself is needed; how it
  signs in with the kept sign-in; what it costs in memory beside a game on the tablet.
- Proof: Lara Croft and the Guardian of Light reaches its menu.
