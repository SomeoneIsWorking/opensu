---
id: 242
title: The Ally's power limits go back to the firmware's defaults after openSU sets them
status: investigating
created: 2026-12-06
updated: 2026-12-23
---

# The Ally's power limits go back to the firmware's defaults after openSU sets them

Found 2026-12-06 on the ROG Ally while showing the profile's limits (no player report yet).

## Observed

At 21:32 the root helper ran `power balanced 12` (half of a sustained maximum of 25 W then). At
21:50 the platform profile still read `balanced`, but every armoury limit sat at its default:
`ppt_pl1_spl` 30 (max 30, default 30), `ppt_pl2_sppt` 43, `ppt_pl3_fppt` 53, the Performance
figures. The Ally was on its charger with the battery full.

## Expected

The limits the profile set hold until a profile is chosen again.

## Cause

The kernel's asus-armoury driver holds two sets of limits, one for the charger and one for the battery
(`asus-armoury.c:get_current_tunables`), each with its own range: at most 30 W sustained on the charger and 25 W on
the battery. openSU set the limits once, as the profile was picked (`host::ArmouryPowerProfiles::set`), so the other
set still held the firmware's defaults when the charger went in or out, and after every start.

## Fix

The profile picked in openSU is saved (`settings::Settings::powerProfile`), and every 5 s
`app::SystemControls::poll` has it kept (`host::PowerProfiles::keep`): the limits are set again when the range changed
or the firmware's default is back. A limit another program set is left alone, and nothing is kept until a profile was
picked. `power_profiles_test` and `system_controls_test` cover it.

## Left

- Seen on the Ally: a profile picked, the charger taken out and put in, the limits read each time.
