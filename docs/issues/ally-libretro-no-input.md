---
id: 203
title: Libretro games take no input on the Ally
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# Libretro games take no input on the Ally

Reported 2026-12-03 (ROG Ally, 70bb286f): libretro games also take no input on the Ally, so
they cannot be played.

## Observed

A game run by the built-in libretro runner ignores the Ally's controls.

## Expected

The Ally's pad plays the game.

## Cause

`src/retro/joypad.cpp:Joypad::sticks` gave a port to any pad whose sticks read anything but exactly
zero. The Ally's own pad (`/dev/input/event4`), which the shell grabs and forwards through its
virtual pad, rests a little off zero, so the runner gave it port 1 at launch
(`/dev/input/event4 plays port 1`, `/dev/input/event8 plays port 2`), and every press arrived on
the virtual pad as player 2. Reproduced 2026-12-03 on the Ally: Super Metroid's attract demo did
not leave on Start written into event4, while the virtual pad carried the press.

## Fix

A stick takes a port only when pushed as far as the shell's translator takes for a direction
(`gamepad::stickDirectionAt`); `joypad_test` covers a drifting stick.

Shown 2026-12-03 on the Ally (a83b56de): Super Metroid launched, A written into the pad's own
device, and the runner logged `/dev/input/event8 plays port 1`.
