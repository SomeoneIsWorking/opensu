---
id: 421
title: The battery icon shows a charger plugged in or out only a while later
status: investigating
symptom: After unplugging the charger, the charging icon stays for a good while
state_items: []
tags: [battery, hud]
created: 2026-12-22
updated: 2026-12-22
---

# The battery icon shows a charger plugged in or out only a while later

Reported 2026-12-22 (the Ally, openSU 0.7.2-406): the charger was unplugged and the charging icon changed only
much later. It should change at once, both ways.

Read in the source: openSU already hears the kernel's `power_supply` events and reads the battery again at each
(`src/app/machine_status.cpp:MachineStatus::service`, in `TopBarClock` until 2026-12-23, since 8d4660a68, which the Ally's build has). It reads through
`SDL_GetPowerInfo`, which asks UPower. If UPower has not taken in the change by then, the old state stays until
another event or the next minute. Not measured yet.

UPower's own history on the Ally shows the battery also takes its time: plugged in at 20:42:39 it was
`pending-charge` for 5 s before `charging`.

To settle it: `~/agents/opensu/powerlog.py` on the Ally logs the kernel's events, the charger, the battery and
UPower with their times; it needs one unplug and one plug.
