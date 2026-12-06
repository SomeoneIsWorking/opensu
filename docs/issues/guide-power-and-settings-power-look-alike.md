# Guide's Power and Settings' Power look like one setting

Status: open.

The player, 2026-12-06 (ROG Ally): Power in the Guide menu and Power in Settings look like
duplicates (though they differ) and should be made distinct somehow.

## Observed

The Guide's Power (Sleep, Restart, Shut down) and Settings' Power (Power profile, Power limits) share
the name and the lightning-bolt icon (`quick/power.svg`), which Shut down's row carries as well.

## Expected

Each says what it is at a glance.

## Decision

Settings' category and its Quick settings tab become Performance (the profile, the limits, and the
limits' figures to come), keeping the bolt; the Guide's Power keeps its name and takes a power button
(a circle broken by a line), as Shut down does. Their ids (`power`) stay, so pinned Quick settings
rows and `/settings/open` keep working.
