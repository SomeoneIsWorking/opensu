---
id: 607
title: A hidden game run copies games into its test home and leaves them behind
status: open
symptom: scratch/game-run holds a home with a whole game in it after a run
state_items: []
tags: []
created: 2026-12-29
updated: 2026-12-29
---

# A hidden game run copies games into its test home and leaves them behind

Reported 2026-12-29: the repository's folder had grown to 26 GB, 9.8 GB of it one test home with a copied game in
`scratch/game-run/`. `tools.game_run` has to read games and prefixes where they are, and remove its folder when it ends,
stopped runs included.
