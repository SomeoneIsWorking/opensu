---
id: 256
title: Stream latency
status: open
created: 2026-12-08
updated: 2026-12-08
---

# Stream latency

The player, 2026-12-08 (device not named):

> Can we reduce stream latency?

## Observed

Not yet measured for this report. Recorded before: capture to submit 38 ms p50, 70 ms p95 on the
Kirin T90A tablet over Wi-Fi (HEVC 720p, decode about 11 ms, CPU YUV conversion about 10 ms,
`docs/design/lan.md`); about 111 ms against 26 ms on a Mac over Wi-Fi with the playout delay
absorbing its link's stalls (`docs/issues/mac-guest-frame-rate.md`).

## Next

Measure each stage (capture, encode, wire, decode, wait, show) on the pairs the player streams
between, then remove the largest.
