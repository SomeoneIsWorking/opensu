---
id: 147
title: A hardware codec's rate takes many seconds to fall when the link drops sharply
status: resolved
created: 2026-12-02
updated: 2026-12-02
---

# A hardware codec's rate takes many seconds to fall when the link drops sharply

Status: fixed 2026-12-02.

Seen 2026-12-02 on Fedora (hidden host and guest, 8cc84e3b): the link was capped at 5 Mbit/s four
seconds into a PyroWave stream at 200 Mbit/s. PyroWave was given up for HEVC at 13.8 Mbit/s,
planned from 23 Mbit/s delivered over a window that began before the cap. The host then went
10.3, 7.7, 5.8, 4.4 Mbit/s, one step every 3.6 s. For those 11 s the guest lost nearly every frame
(windows of 100 % and 98 %), and it dropped 730 of about 3700 frames in the run.

Expected: when the link is full, the rate comes down to what it carries within a second or two.

Owner: `src/stream/link_rate.cpp` `LinkRate::judge`. A hardware codec steps down a quarter after
three lossy windows, on purpose, because a calm picture delivers far less than the link carries
and a Wi-Fi scan loses a second or two at any rate. What's missing is a way to tell a full link
(the host sending more than arrives, window after window) from a passing loss, and to drop to what
arrived in the first case. The same applies to a real link that falls away, such as a tablet
carried away from the router.

Fix: three lossy windows that lost more than half of what was sent are a full link, and the rate
falls to 85 % of what arrived instead of a quarter. A calm picture's noise loses far less and still
steps a quarter (`stream_test` `aCalmPictureKeepsItsRateAfterALoss`). Checks: `stream_test`
`aFullLinkFallsToWhatArrives` (a link carrying 13.3 of 40 Mbit/s: 30 after 5 s before, 11.3
after), and the same Fedora run: HEVC went from 14.5 to 4.2 Mbit/s 2.6 s after the switch, held
there with no lossy step, and the guest dropped 201 frames against 730.
