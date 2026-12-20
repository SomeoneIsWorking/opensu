---
id: 386
title: The Ally's battery drains fast, even while only streaming
status: open
created: 2026-12-20
---

# The Ally's battery drains fast, even while only streaming

Reported 2026-12-20 (the Ally): the battery runs down very quickly, even when the Ally only
streams a game from the PC; the user suspects the battery itself is worn.

Read 2026-12-20 from `/sys/class/power_supply/BAT0` (while charging, at 98%): it holds 28.1 Wh of
its 40.0 Wh design, about 70% of new, so the battery is worn and every run is about 30% shorter.
Its cycle count reads 0, which the firmware does not report.

Still to measure: the draw while streaming on battery (`power_now`, with the GPU and CPU power
levels) against the draw at openSU's idle home screen, to tell what streaming itself costs on top
of the worn battery.
