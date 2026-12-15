---
id: 293
title: Battery and the like cannot be seen while a game plays
status: resolved
created: 2026-12-15
updated: 2026-12-15
---

# Battery and the like cannot be seen while a game plays

Reported 2026-12-15 (Fedora): with a game running there is no way to see the device's battery and
similar status (the clock, Wi-Fi). Expected: Quick settings, opened over the game, shows them.

## Reproduced

Hidden run of the installed build (HEAD e3db1788) with `OPENSU_BATTERY=65,charging`: the clock and
battery live only in the top bar's status pill, which is the shell's Home chrome. Over a running
game the top bar is not drawn, and Quick settings over Home covers the pill with its panel; the
panel itself shows its title, tabs and rows and nothing of the device. Wi-Fi is read nowhere.

## Cause

`src/app/quick_settings_panel.cpp:QuickSettingsScreen::build` had no status of the machine, and
no owner read Wi-Fi.

## Fix

Under its title Quick settings shows one line: the clock as the top bar spells it, the machine's
battery ("Battery 65%, charging") and Wi-Fi ("Wi-Fi 72%", or "No Wi-Fi" with a wireless interface
down); a machine without a battery or a wireless interface leaves those out
(`QuickSettingsPanel::status`). The battery and Wi-Fi are read as the panel opens and again when
the clock's minute turns, never per frame. Wi-Fi comes from the new `device::WifiReader`: the first
wireless interface under /sys/class/net that is up, its signal from /proc/net/wireless (dBm scaled
0-100 as NetworkManager does, else the link quality out of 70); Windows, macOS and Android have no
backend yet and show no Wi-Fi.

Proof: hidden run in a headless Gamescope with Super Metroid running on the built-in Snes9x and
Quick settings opened over it (`/quick/open 1`): the panel reads "18:11 · Battery 65%, charging";
the same over Home. Fedora has no wireless interface, so its Wi-Fi part is shown by
`tests/device/wifi_test.cpp` (a fake sysfs and /proc table: -56 dBm reads 88%, an interface down
reads No Wi-Fi, a wired-only machine has none), not on screen.
