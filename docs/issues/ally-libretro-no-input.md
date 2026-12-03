# Libretro games take no input on the Ally

Reported 2026-12-03 (ROG Ally, 70bb286f): libretro games also take no input on the Ally, so
they cannot be played.

## Observed

A game run by the built-in libretro runner ignores the Ally's controls.

## Expected

The Ally's pad plays the game.

## Cause

Not traced yet. The Ally build is the first with the shell as a desktop window and games on the
stage (525e8032).
