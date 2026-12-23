---
id: 497
title: The Ally gets above 90 °C on Balanced+ and Performance
status: open
symptom: within a minute of picking Balanced+ or Performance in a heavy game the processor is at 90 to 94 °C
state_items: []
tags: [power, ally, temperature]
created: 2026-12-23
updated: 2026-12-23
---

Told by the user on 2026-12-23 as not acceptable. They also expected Balanced to be 15 W where 12 W was measured: that
is the battery's limit staying in force on the charger ([242](armoury-limits-reset-after-set.md)).

## Measured

I Am Fish, Level 3, on the charger, each step measured for about ten seconds within a minute of picking it:

| Step | Draw | Rate | Temperature |
| --- | --- | --- | --- |
| Balanced, 15 W sustained, after minutes | 15 W | 28 fps | 67 °C |
| Balanced+, 22 W sustained | 32 W | 38 fps | 90 °C |
| Performance, 30 W sustained | 35 W | 39 fps | 94 °C |

Balanced+ was still inside its short boost: the root helper scales the slow and fast limits with the sustained one, to
32 and 39 W for 22 W. Its lasting draw, rate and temperature are not measured. The last watts buy almost nothing: 32 to
35 W is one frame a second.

## Cause

Nothing in openSU looks at the temperature on the fixed steps. Only Adaptive has a limit ("Warmest"), and by itself that
one is off.

## Fix to make

- The Warmest limit holds on every step, 85 °C unless the player picks another, on the charger and on the battery.
- Over it the limit comes down step by step as Adaptive's does, on the step's own platform profile so Performance keeps
  its fan curve, and rises back to the step's own limit once it is cooler.
- Balanced+'s boost is held closer to its sustained limit.
- Shown on the Ally with I Am Fish on each step for minutes: draw, rate, temperature and fan speed.
