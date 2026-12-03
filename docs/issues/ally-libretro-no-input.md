# Libretro games take no input on the Ally

Reported 2026-12-03 (ROG Ally, 70bb286f): "Also Libretro games don't accept input on Ally for
some reason, I can't play them."

## Observed

A game run by the built-in libretro runner ignores the Ally's controls.

## Expected

The Ally's pad plays the game.

## Cause

Not traced yet. The Ally build is the first with the shell as a desktop window and games on the
stage (525e8032).
