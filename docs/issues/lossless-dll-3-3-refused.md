---
id: 418
title: Frame generation refuses the Ally's Lossless.dll 3.3.0.0
status: open
symptom: Frame generation never runs on the Ally; Gamescope logs "resource 303 (Copy) missing"
state_items: []
tags: [frame-generation, gamescope]
created: 2026-12-22
updated: 2026-12-22
---

# Frame generation refuses the Ally's Lossless.dll 3.3.0.0

Seen 2026-12-22 in the Ally's Gamescope log, for every game started: `Lossless.dll 3.3.0.0: resource 303
(Copy): missing`. Found while tracing issue 416; not reported by the player.

Next: list that file's resources against the ones the reader expects, and see whether openSU tells the player
that frame generation is off.
