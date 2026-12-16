---
id: 322
title: The stage keeps running after its openSU is killed
status: fixed
created: 2026-12-16
updated: 2026-12-16
---

# The stage keeps running after its openSU is killed

Seen 2026-12-15 on the Ally (288: radeonsi aborted openSU while it hosted a game): the game and the
stage kept running without openSU. Reproduced 2026-12-16 on the Ally: a windowed openSU
(0.7.2-171-g2135810d) brought up `opensu-44031-stage.scope`; after `kill -9 44031` the scope
was still active 5 s later, and stayed until stopped by hand.

Expected: an openSU that dies takes its stage with it.

Cause: `session::runStageKeeper` (src/session/game_stage.cpp) waited in `pause()` for the stage's
scope to stop. Only the shell's `GameStage` stops that scope, so a killed or crashed shell left it
running until the next openSU started (`launch::OrphanedScopes`).

Fix: the shell passes its pid to the keeper (`--stage-keeper REPORT PID`). The keeper watches it
through a pidfd and returns once that openSU has ended; Gamescope then ends with its only child,
and the scope empties.

Shown 2026-12-16 on the Ally: `kill -9` of a windowed openSU (0.7.2-173) brought
`opensu-21005-stage.scope` down within 4 s; the stage's log read "openSU 21005 ended without stopping the stage; ending it",
then Gamescope's "Primary child shut down".
