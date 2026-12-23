---
id: 486
title: Hello Neighbor runs slowly on the Ally
status: wontfix
symptom: Hello Neighbor, played with Toy Box on the Ally in the TV setup, is slow
state_items: []
tags: [performance, hello-neighbor, ally]
created: 2026-12-23
updated: 2026-12-23
---

Not openSU's work: the user gave it to a separate agent the same day, before anything was measured or changed here. What
that agent finds in openSU or its OS (the power profile, for one) becomes an issue of its own.

Asked by the user on 2026-12-23 (through the Fedora coordinator): try to make it faster on the Ally itself.

To measure once, together: frame time, CPU and GPU load, clocks and power, in a heavy place in the house with Toy Box
loaded, in the TV setup; then the same with Toy Box off.

Leads, not yet measured:

- `GameUserSettings.ini` asks for 3840x2160 with `sg.ResolutionQuality=40`: about 1536x864 is drawn, but the final
  passes and the interface are at 4K. Foliage is at 3, the other groups at 1. There is no frame limit.
- `platform_profile` reads `balanced` on the charger with no game running, the same open question as in the Supraland
  issue.
- It is Unreal 4.20, so `Engine.ini` and `Scalability.ini` take console variables: 1080p output, foliage, shadows and
  a steady frame limit are to be tried, each reversible with the original files kept.
