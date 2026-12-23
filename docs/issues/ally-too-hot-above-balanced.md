---
id: 497
title: The Ally gets above 90 °C on Balanced+ and Performance
status: investigating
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
| Balanced, 15 W sustained, after minutes | 15 W | 28 fps, 20 fps in every later run at the same spot | 67 °C |
| Balanced+, 22 W sustained | 32 W | 38 fps | 90 °C |
| Performance, 30 W sustained | 35 W | 39 fps | 94 °C |

Balanced+ was still inside its short boost: the root helper scales the slow and fast limits with the sustained one, to
32 and 39 W for 22 W. Its lasting draw, rate and temperature are not measured. The last watts buy almost nothing: 32 to
35 W is one frame a second.

## Cause

Nothing in openSU looks at the temperature on the fixed steps. Only Adaptive has a limit ("Warmest"), and by itself that
one is off.

## Fix

The user then asked for hard limits: the Ally at times gets too hot to touch.

- The Warmest limit holds on every profile, picked or not, charger or battery: 75 °C, or the player's pick from 65 to
  85 °C. There is no "no limit" any more.
- `app::PowerControl::cool` reads the temperature every two seconds and lowers what the chip may take by 2 W, or 6 W
  when it is more than 5 °C over, on the profile's own fan curve; it gives a watt back at a time once the chip is
  4 °C under (`host::cooledWatts`). A start from cold can pass the limit for some seconds.
- The limit is the chip's own temperature. The Ally has no sensor for its case, so how warm the case gets is only
  known by touch.

The first build with it on the Ally (0.7.2-729, 2026-12-23) never lowered anything: it asked for 13 W and was refused.
`host::ArmouryPowerProfiles` took the root helper only when it was byte for byte the one that openSU carries, and the
agent switch had just added a command to it. The power command had not changed, so any version of the helper sets the
power now; a new command is what an older one refuses.

## Left

- Seen on the Ally: I Am Fish on each profile for ten minutes; temperature, draw, rate, fan speed, and how the case
  feels.
