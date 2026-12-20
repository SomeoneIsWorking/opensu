---
id: 377
title: The remote guest's pad does nothing in Clair Obscur: Expedition 33
status: resolved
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

## Cause

`gamepad/dualshock4_report.cpp` (`DualShock4Report::descriptor`) declared input report 1 as 63
vendor-defined bytes. hid-playstation reads the report raw and was unaffected, but Wine's XInput
builds a pad from the descriptor's usages: an XInput probe run in the game's Wine session found
the pad (`automatic Sony fallback 1`) with no buttons, hat or axes (`HidP_GetButtonCaps` returned
`0xc0110004`, `Missing axis ThumbLX`), so every state read was zero.

## Fix

Report 1 now declares a DualShock 4's controls over the same bytes: X, Y, Z, Rz sticks, a hat, 14
buttons, the 6-bit counter, Rx and Ry triggers, then 54 vendor bytes. `virtual_dualshock4` passes
(hid-playstation still binds and reads it).

## Check

With a guest on the Ally, the same probe (`XInputGetState` in the game's prefix) reports the pad's
buttons, and Expedition 33 answers the Ally's buttons.

Proven 2026-12-20 on build 0.7.2-374: with the Ally as guest the probe read the stick at centre with
no missing usages, and the player confirmed the buttons work in Expedition 33.
