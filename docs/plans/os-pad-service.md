---
id: 315
title: One pad service gives the whole OS openSU's calibrated pads
status: in-progress
created: 2026-12-16
---

# One pad service gives the whole OS openSU's calibrated pads

Asked for 2026-12-16 (ROG Ally, Fedora; through the coordinator, after
[issue 314](../issues/ally-guide-button-dead.md)): every program on the machine, not only openSU's
games, should see the Ally's Guide button and should get the calibrated virtual pads.

## To build

- An openSU pad service owns the physical pads for the whole OS: grabbed, so no other program reads
  them.
- It applies the player's calibration and Hall correction from openSU's settings.
- It merges the Ally Config device's keys into the Ally's pad: the left button is Guide, the right
  button the quick menu.
- It gives every program calibrated virtual pads whose rumble and lights still work.
- openSU's shell and every other program read those pads. openSU never applies the calibration a
  second time, and its own virtual pads for a game never loop back onto the service's pads.
- Without the service (another distro) openSU works as it does today.

## Design

To follow.
