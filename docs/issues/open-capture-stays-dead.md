---
id: 512
title: The stage's picture stands still after the stage restarted
status: resolved
symptom: Gamescope's stream is paused
created: 2026-12-23
updated: 2026-12-23
---

# The stage's picture stands still after the stage restarted

Whoever shows the stage while it restarts, the shell with a game whose process lives on or with Steam's own page in
front, kept its last picture.

Cause: `stream::StageCapture` opened its link with the first subscriber and closed it with the last, and nothing told it
that the Gamescope at the other end was gone.

Fix: the capture keeps the run of the stage its link is to (`GameDisplay::run`, 510). `StageCapture::service`, each turn
of the loop, closes a link to a stage that ended and opens one to the stage that came back, at the size its subscribers
ask.

Checked by `tests/stream/stream_test.cpp` (`aStageThatCameBackIsLinkedAgain`).

Shown 2026-12-24 on Fedora with `--hidden --stage`, a game whose process outlives its window, the run's own stage scope
stopped and vkcube started on the stage that came back: two of the shell's frames 0.7 s apart were the same with
0.7.2-757 and differ with the fix, the cube turning. Not run: a stream to a guest across a restart; it subscribes to the
same capture.
