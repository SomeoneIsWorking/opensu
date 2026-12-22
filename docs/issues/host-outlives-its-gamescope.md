---
id: 144
title: An openSU whose nested Gamescope died keeps running
status: resolved
created: 2026-12-02
updated: 2026-12-22
---

# An openSU whose nested Gamescope died keeps running

Seen 2026-12-01 and 2026-12-02 on Fedora, in hidden host runs (`tools/screenshots/shell.py`
`HeadlessGamescope`) for the remote play proofs. Once the test closed its headless Gamescope, the
openSU inside it stayed alive under its `gamescopereaper` and ignored SIGTERM; only SIGKILL
ended it. Three of them were left at once. A later host's capture then went to "Gamescope's stream
is unconnected" after its first resize, and its guest got no pictures, until they were killed.

Expected: when the Gamescope an openSU runs inside goes away, it ends cleanly, and SIGTERM
ends it in any case.

## Superseded (2026-12-22)

By [shell-outlives-its-gamescope](shell-outlives-its-gamescope.md), the same symptom traced: the main
loop waited without end in SDL's swapchain acquire. The SDL fork's acquire now fails when the display
connection is lost (984706676); shown on Fedora 2026-12-16, the unit inactive within 2 s of its
Gamescope's death.
