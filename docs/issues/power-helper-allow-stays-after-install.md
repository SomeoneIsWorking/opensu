# Power limits keeps offering Allow after the helper is installed

Status: open.

The player, 2026-12-06 (ROG Ally): installing the power helper does not remove the option until power
settings are switched; once installed it should say so (uninstall optional), and
the distro version can always have it installed.

## Observed

Settings › Power › Power limits › Allow installs the root helper, and the row still offers Allow
until the power profile is switched.

## Expected

Once installed the row says so at once. In the distro the helper is part of the image, always
installed.
