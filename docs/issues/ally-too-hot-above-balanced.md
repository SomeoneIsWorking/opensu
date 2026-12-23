---
id: 497
title: The Ally gets above 90 °C on Balanced+ and Performance
status: resolved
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
  when it is more than 5 °C over, on the profile's own fan curve. A start from cold can pass the limit for some seconds.
- The limit is the chip's own temperature. The Ally has no sensor for its case, so how warm the case gets is only
  known by touch.

The first build with it on the Ally (0.7.2-729, 2026-12-23) never lowered anything: it asked for 13 W and was refused.
`host::ArmouryPowerProfiles` took the root helper only when it was byte for byte the one that openSU carries, and the
agent switch had just added a command to it. The power command had not changed, so any version of the helper sets the
power now; a new command is what an older one refuses.

## The first limit made the game stutter

With 0.7.2-734 the limit reached the chip and held it to 78 °C at most, but on Balanced and Balanced+ I Am Fish went
30, 19, 10, 31 fps in waves of 20 to 50 s (2026-12-23, Level 3, charger). Read from the same log:

- The heat comes from the boost, not from the sustained limit. Balanced's 15 W sustained lets the chip draw 22 W for
  a minute or more after every written limit, and that passes 75 °C; its 15 W for good sits at 67 to 70 °C.
- `app::PowerControl::cool` lowered the sustained limit, several times within the seconds the chip needs to answer, to 7
  and 11 W (the 10 fps), then raised it a watt at a time, and each raise started a new boost.
- At 19 W drawn it held 73 °C and a steady 29.5 fps.

`host::HeatLimit` now caps what the chip draws: the boosts first, the profile's sustained limit only once they are gone.
It starts from the draw that was too warm, cuts by how far over it is, and waits 12 s for the answer (4 s when it is far
over). It gives power back only while the cap is what holds the chip: a watt after 20 s under the temperature, three
after 6 s when it is 8 °C under. It lets go when the game wants less than its profile gives. `power_governor_test` runs
it against a chip with the measured heat and boost: after two minutes the limit rests on every profile, under 77 °C.

Seen with 0.7.2-742 (first version, same level, Balanced, 3 minutes): one trim to 13/19/23, no waves; 30 fps, then 27,
then 12 to 15 fps once the boost ended, at 13 W and 63 °C. Two faults showed. While the level loaded, a spike of some
seconds to about 80 °C cost 6 W at once, under the profile's own 15 W, and the level loaded at 9 W for 24 s; a spike
under four seconds costs nothing now, and the power returns sooner. The 13 W are the older helper's.

The root helper's `power` takes the most the boosts may be. The Ally's older helper gives them their fixed share, so
with it the sustained limit is lowered to the one whose boost is the cap (13 W for 19 W); Settings ›
Performance › Power limits offers "Update" for it. Fixed limit and Adaptive hold the boosts to their watts too.

## Shown

0.7.2-744 with the new helper on the Ally (2026-12-23, I Am Fish, Level 3, charger, limits 15/19/19 written once
while loading and then left alone):

| Part | Draw | Rate | Processor at most |
| --- | --- | --- | --- |
| Menu and loading | | 17 fps at least | |
| Balanced, two minutes until the boost ended | 19 W | 22 to 25 fps | 75 °C |
| Balanced after that | 15.4 W | 19 to 20 fps | 71 °C |
| Balanced+, 77 s, 19/19/19 | 19 W | 25 fps | 76 °C, still rising by a degree in half a minute |

No waves. Performance was not run with this build; it is held by the same limit. How warm the case feels is the
player's to say.
