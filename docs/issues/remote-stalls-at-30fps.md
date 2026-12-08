---
id: 145
title: The guest gets no picture for seconds at a time after asking for 30 frames a second
status: resolved
created: 2026-12-02
updated: 2026-12-02
---

# The guest gets no picture for seconds at a time after asking for 30 frames a second

Status: fixed 2026-12-02.

Seen 2026-12-02 by the Mac session (MacBook Air M2 guest, a779db11, hidden run, host link capped
at 15 Mbit/s, Roboquest on HEVC). After 33 % of frames were lost or late, the guest asked for
30 frames a second; that ask was never taken back. Then the picture stopped twice for about 7 s
while packets kept arriving:

```
22:39:49.932 [video] 33% of frames were lost or late: asking for 30 frames a second (0 is all)
22:40:00.911 [video:warn] no picture for 5 s: 2790 packets came in that time
22:40:02.713 [video] pictures again after 3725 packets without one
22:40:15.497 [video:warn] no picture for 5 s: 2801 packets came in that time
22:40:18.023 [video] pictures again after 4113 packets without one
```

Two earlier runs at the same cap asked for 45, had the ask taken back after 5 s, and didn't stall.

Expected: a lowered rate never leaves the guest without pictures; a lost frame costs at most the
time to the next keyframe the guest asks for.

Not yet traced: whether the guest drops every frame waiting for a keyframe that never comes, or
the host's 30 fps pacing throws the frames away.

Mac check, 2026-12-02 (046335b8, hidden, 15 Mbit/s cap, Roboquest, about 90 s): the host peaked
at 15.0 Mbit/s against 17.2 and 17.4 before, and no picture stopped after the first. What remains,
the saw at the ceiling, is `docs/issues/remote-rate-saws-at-the-ceiling.md`.
