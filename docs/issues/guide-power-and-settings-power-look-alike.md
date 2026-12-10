---
id: 237
title: Guide's Power and Settings' Power look like one setting
status: resolved
created: 2026-12-06
updated: 2026-12-06
---

# Guide's Power and Settings' Power look like one setting

The player, 2026-12-06 (ROG Ally): Power in the Guide menu and Power in Settings look like the same
settings twice, though they differ; they should be told apart, how is open.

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

## Fix

Settings' category and the default Quick settings category read Performance with the bolt; the
Guide's Power row and its Shut down row carry `menu/power-button.svg`. Shown on the Ally 2026-12-06:
Settings › Performance (Power profile, Power limits) and the Guide's Power page (Sleep, Restart,
Shut down with the power button). A Quick settings layout the player saved keeps the name it has.
