---
id: 651
title: A game that listens to one pad got the Ally's own, never the Xbox pad that started it
status: investigating
symptom: Country-Box on the Ally ignores the Xbox pads; Make it player 1 changes nothing
state_items: S003
tags: gamepad, ally, player-order
created: 2026-12-30
updated: 2026-12-30
---

# A game that listens to one pad got the Ally's own, never the Xbox pad that started it

Reported 2026-12-30 (Ally): Country-Box does not take the Xbox controllers, and the player wants to
order the controllers from openSU. Whichever controller starts a game is to be its player 1; the
others can then be put in order.

## Cause

`EvdevPads::applyLent` had each pad drive the virtual pad opensu-pads made for it. SDL lists those by
joystick number, so the one of the Ally's own controls, made at boot, came first whatever the order
in openSU, and Country-Box opens only the first pad. Plan 350's order reached only games whose
virtual pads openSU makes itself.

## Fix

`EvdevPads::seatPlayers` shares the virtual pads out in player order: player 1 plays the one a game
lists first (`listingOf`). The pad that started the game leads (`PadSource::setLead`) until the game
is over or the player sets an order, which a running game takes at once.

Left: a look on the Ally with the Xbox pads.
