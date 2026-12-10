---
id: 233
title: Power limits keeps offering Allow after the helper is installed
status: resolved
created: 2026-12-06
updated: 2026-12-06
---

# Power limits keeps offering Allow after the helper is installed

The player, 2026-12-06 (ROG Ally): installing the power helper leaves its option until the power
settings are switched; once installed it should say so (offering an uninstall is open), and the
distro's build can always have it installed.

## Observed

Settings › Power › Power limits › Allow installs the root helper, and the row still offers Allow
until the power profile is switched.

## Expected

Once installed the row says so at once. In the distro the helper is part of the image, always
installed.

## Cause

`app::ShellApp` read the system controls again when the install finished but left the settings
page's rows as built (`SettingsController` keeps them until `refresh`), so Allow stayed until a
change to a setting rebuilt them. An installed helper had no row of its own either.

## Fix

The settings page is rebuilt when the install finishes, and `host::PowerProfileState::helper` says
unused, wanted or installed: wanted offers Allow, installed shows "Power limits · Installed".
Shown on the Ally 2026-12-06 with the helper the player installed: Settings › Power lists Power
profile and "Power limits — openSU sets them itself — Installed". The rebuild at the end of an
install is not shown again: installing again asks for the player's password. No uninstall is offered.
In the distro the image carries the helper, so the row reads Installed from the first start.
