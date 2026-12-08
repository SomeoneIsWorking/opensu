---
id: 236
title: Global game settings sit under Emulators
status: resolved
created: 2026-12-06
updated: 2026-12-06
---

# Global game settings sit under Emulators

Status: fixed 2026-12-06: Global is the one row of Settings › Game settings, after Library
(`app::LayerSettings::gamesPage`); Emulators keeps Libretro, Consoles and Built-in cores.

The player, 2026-12-06 (ROG Ally): Emulators › Global looks like global game settings,
which then should not sit under Emulators.

## Observed

The layered settings' Global layer, the defaults every game takes, is reached as Settings ›
Emulators › Global.

## Expected

The defaults for every game are reached as game settings in their own place, not under Emulators.
