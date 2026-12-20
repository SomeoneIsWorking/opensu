---
id: 377
title: The remote guest's pad does nothing in Clair Obscur: Expedition 33
status: open
created: 2026-12-20
---

# The remote guest's pad does nothing in Clair Obscur: Expedition 33

Reported 2026-12-20 from the Ally: Expedition 33, streamed from the Fedora host over remote play,
cannot be played because no button works.

## What is known

- The host runs the game (`own:2`, `Expedition33_Steam.exe`) under GE-Proton11-19 through umu in
  the host's own prefix. The guest's pad is the host's virtual DualShock 4 (uhid, 054c:05c4,
  `event20` and `hidraw6`).
- The game's `winedevice.exe` holds `hidraw6` open, so Wine's winebus reads the pad over hidraw.
- GE-Proton maps a Sony hidraw pad to XInput (`PROTON_SONY_AUTO_XINPUT=1`) and withdraws that
  mapping once the process reads native Sony reports.
