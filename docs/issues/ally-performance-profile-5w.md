---
id: 227
title: Performance cut the Ally to 5 W
status: resolved
created: 2026-12-06
updated: 2026-12-06
---

# Performance cut the Ally to 5 W

The player, 2026-12-06 (ROG Ally), relayed by the psxport session: switching the Ally to
Performance in openSU's power settings made it much worse, and going back to Balanced made it
better; they asked whether the performance settings are broken.

## Observed

After Performance (14:50): `platform_profile` performance, every core near 545 MHz under load, GPU
at its lowest clocks, nb-wmi `ppt_*` limits 5 W.

## Expected

Performance gives the most power PowerStation allows (`MaxTdp`, 30 W on the Ally).

## Cause

PowerStation 0.10.2 `asus_wmi.rs:set_tdp` writes SPL through asus-armoury and then nb-wmi
`ppt_platform_sppt` = TDP + Boost, where Boost is that nb-wmi node minus armoury's SPL. The nb-wmi
node returns the last value written to it, which was 5, so Boost read -25 (journal: "Found current
boost: -25") and TDP 30 wrote a 5 W limit. `src/host/power_profiles.cpp:PowerStationProfiles::set`
left Boost as PowerStation computed it.

## Fix

`set` writes `Boost` 0 between `PowerProfile` and `TDP`, which rewrites the nb-wmi node so the TDP
write's Boost reads 0. The proper fix is PowerStation's (never mix armoury SPL with nb-wmi nodes);
no upstream issue filed.

Shown on the Ally 2026-12-06: from Boost -25 and `ppt_platform_sppt` 5 (the reported state, set over
D-Bus), Quick settings' Power profile (`/quick/row system.powerProfile -1`, then `1`) gave balanced
TDP 15, Boost 0, `ppt_platform_sppt` 15, then performance TDP 30, Boost 0, `ppt_platform_sppt` 30.

The player's idea, relayed the same day: a root helper in openSU for power, like the RGB one,
with an install option. Not needed for this fix (PowerStation writes as root); not built.

The player, 2026-12-06 (Fedora desktop) leaned towards the root helper, and asked for PowerStation's
AI policy to be checked before opening an issue there.
