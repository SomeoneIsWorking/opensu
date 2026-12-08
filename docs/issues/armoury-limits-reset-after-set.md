---
id: 242
title: The Ally's power limits go back to the firmware's defaults after Painted Wall sets them
status: open
created: 2026-12-06
updated: 2026-12-06
---

# The Ally's power limits go back to the firmware's defaults after Painted Wall sets them

Found 2026-12-06 on the ROG Ally while showing the profile's limits (no player report yet).

## Observed

At 21:32 the root helper ran `power balanced 12` (half of a sustained maximum of 25 W then). At
21:50 the platform profile still read `balanced`, but every armoury limit sat at its default:
`ppt_pl1_spl` 30 (max 30, default 30), `ppt_pl2_sppt` 43, `ppt_pl3_fppt` 53, the Performance
figures. The Ally was on its charger with the battery full.

## Expected

The limits the profile set hold until a profile is chosen again.

## Cause

Not traced. The sustained maximum moved from 25 to 30 W between the set and the read, which points at
asus-armoury applying its defaults for a new power source (battery to charger); confirm it by
reading the limits before and after plugging the charger in, then set the profile's limits again
on that change (`host::PowerProfiles`).
