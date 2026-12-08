---
id: 200
title: A Steam game installed on another device offers only Play there, no install here
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# A Steam game installed on another device offers only Play there, no install here

Reported 2026-12-03 (Fedora desktop, eb039121), a screenshot of Zuma's Revenge's details page:
"this says installed but only shows the option to play on Bazzite, no install option either :S"

## Observed

Zuma's Revenge, a Steam game installed on the Ally (bazzite) and not on this PC, shows "On
bazzite", Status "Installed", and the rows Play on bazzite: Steam, Copy to this device, Add to Home,
Hide game, Game settings, More, Back. There is no row to install it here through Steam.

## Expected

The status says where it is installed (on bazzite, not here), and the page offers Install on this
device through Steam (the account owns it) beside Play on bazzite and Copy to this device.

## Cause

`src/library/steam.cpp:Provider::list` lists Steam's install manifests only while Steam is here; the
account's other games are listed only when fumarole is the store (as on the Ally, where Snakebird,
installed on fedora, shows Install). A game installed only on a paired device had no Steam copy
here to install.

## Fix

`library::assemble` adds a not installed Steam copy of each paired device's Steam game Steam here
does not list, while Steam is ready here. The page then shows Install (Steam) above Play on
<device>, and Status is this device's. Shown 2026-12-03 on fedora with Halls of Torment (only on
bazzite): Install, Play on bazzite: Steam, Copy to this device, Status Not installed. Install
itself is Steam's existing install path and was not started. A game the paired device's account
owns and this one's does not also gets the row; what Steam's installer does then is not checked.
