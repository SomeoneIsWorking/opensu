---
id: 513
title: A stage that is ending still gives its names, which another Gamescope can have by then
status: resolved
symptom: the display gamescope-0 to watch Gamescope's windows is back
created: 2026-12-24
updated: 2026-12-24
---

# A stage that is ending still gives its names

A Gamescope that is stopped lets go of its sockets and its name first and ends some time later. Until its process had
ended and `session::GameStage` had looked, at most 0.2 s after that, the stage still gave its names. When another
program's Gamescope took the name in that time, a lost connection was opened again to that one, and a game launched then
would have started there.

Shown 2026-12-23 by `tests/session/stage_return_test.cpp`, whose stand-in Gamescope lets go of its sockets a second before
it ends: the window list was the other Gamescope's while the stage was ending. Not seen in play.

Cause: `GameStage::display` gave the names until `runOnce` saw the process end.

Fix: `GameStage` holds a connection to the stage that it only watches. `display` looks at it first and gives no names
once Gamescope has closed it, which it does before it lets go of its name.

Shown 2026-12-24 on Fedora with `--hidden --stage`, the run's own stage scope stopped: the names were withheld 0.3 s
before the stage's process had ended, and nothing was tried under them until the stage was back. In the runs before,
each holder had tried them once in that time.
