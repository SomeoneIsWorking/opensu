---
id: 480
title: A 60 fps game streamed at 30 a second can come in uneven steps
status: resolved
symptom: with the stream rate set to 30, real frames reach the guest 17, 33 and 50 ms apart, so generated motion is uneven
created: 2026-12-23
updated: 2026-12-25
---

# A 60 fps game streamed at 30 a second can come in uneven steps

Found 2026-12-23 on Fedora while proving the vblank times (74): vkcube at 60 fps on a hidden host, `remote.stream-rate`
30, the guest on the same PC. In one run frames came 33 ms apart; in the next, for about 20 seconds, they came 17, 33
and 50 ms apart by turns, and the in-betweens were spread over t 0.1 to 0.9 to match. The PC was building other
projects in both.

Seen again 2026-12-23 in a minute at 30 a second (issue 500's runs): the sends came 16, 33 and 50 ms apart in spells.

Cause (2026-12-25): `src/stream/frame_pace.cpp:FramePace::sent` kept an exact 30 a second schedule. A game near 60 but
not at it (59.94) drifts against that until the due time lies halfway between two captures, and there a millisecond of
jitter picks either one, for as long as the drift takes to pass. The schedule now follows each sent capture by a quarter
of its distance, so it stays on the captures it picks.

Shown by `tests/stream/stream_test.cpp`: two minutes at 59.94 fps asked 30 gave 209 uneven steps before and none after;
none at 58, 59.8, 60 and 60.1 either, and 45 asked still gives 45. Not watched in a running stream since.
