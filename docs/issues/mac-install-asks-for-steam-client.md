---
id: 247
title: Install on the Mac says Steam is not running
status: wontfix
created: 2026-12-08
updated: 2026-12-10
---

# Install on the Mac says Steam is not running

Status: see the end.

The player, 2026-12-08 (MacBook Air), a screenshot of Zuma's Revenge's details page ("On fedora",
Not installed, "Play on fedora: Steam · fumarole") after pressing Install: the toast "cannot install
Zuma's Revenge: Steam is not running", puzzled by it.

Steam comes through fumarole on the Mac too; an install there should go to `fumarole install`, not
wait for the Steam client.

Cause: the Mac's settings had `integrations.steam: true` with no `steamKind`, which
`app/integrations_in_force.cpp:IntegrationsInForce` read as the Steam client; the log showed
`steam=Normal` and "no Steam install found". An unchosen kind now becomes Fumarole when no Steam
client is installed and fumarole is in use (`integration_flow` test `oldSettingsKeepFumarole`).

Shown on the MacBook Air 2026-12-08 (mac-rc, f6632b5f): the log says "in force: steam=fumarole",
settings keep `steamKind` "fumarole", and Install on Zuma Deluxe went through fumarole to the end.
Zuma's Revenge still said "Steam is not running": fumarole listed it with no system, so openSU
did not take it as a fumarole game (fumarole `docs/issues/app-without-oslist.md`, fixed in fumarole
70a6365). A failed install now logs its reason (`[install] <title> (<id>) failed: <why>`).
Status: fixed; Zuma's Revenge's Install through fumarole to be shown on the Mac.

## Abandoned

The user, 2026-12-10, on Fedora (relayed by the fedora session): Mac work is abandoned.
Nothing further is done here.
