---
id: 290
title: openSU should cost nothing while idle with the screen off or dimmed
status: open
created: 2026-12-15
updated: 2026-12-15
---

# openSU should cost nothing while idle with the screen off or dimmed

The player, 2026-12-15 (Fedora), after openSU stopped blocking sleep and dimming
([sleep-and-dimming-blocked](sleep-and-dimming-blocked.md)): when openSU is idle and the screen is
off or dimmed, it should spend nothing on rendering: no frames drawn, no GPU work, its loop asleep
until input, a game or a LAN request wakes it.

Related: [shell-loop-costs-at-rest](shell-loop-costs-at-rest.md),
[idle-shell-main-thread-cost](idle-shell-main-thread-cost.md),
[draw-on-change](../plans/draw-on-change.md). Not yet measured: what an idle openSU costs with the
screen off (DPMS) and dimmed, on Fedora and the Ally, in `perf-units`' terms (instructions retired
per thread, GPU work per second).
