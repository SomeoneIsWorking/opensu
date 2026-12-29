---
id: 603
title: A fan ports plugin, and an SDK ports use to show their options and quick saves in openSU
status: planned
created: 2026-12-29
---

# A fan ports plugin, and an SDK ports use to show their options and quick saves in openSU

Asked 2026-12-29: a plugin for fan ports, and an SDK a port builds in so that openSU shows the port's own options and does its
quick saves. A short design first, then one port as the pilot (psxport or fantastic-quest).

The plugin side starts from the recomps program (`recomplauncher-plugin.md`, 550) and the plugin contract (211).

Added 2026-12-29: a port can hold several games (Tomba! 1 and 2, Spyro 1 to 3, Zelda, Sparks of Hope and Kingdom Battle).
Each of them merges with its own game in openSU, and picking one starts it at once, without the port's own selector.

- The port says which games it holds and how each is started.
- One start argument, the same for every port, agreed with psxport (its collections) first and then with sparks, whose
  players asked for the same from Steam.
