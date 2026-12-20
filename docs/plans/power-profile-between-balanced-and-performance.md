---
id: 387
title: A power profile between Balanced and Performance
status: planned
created: 2026-12-20
---

# A power profile between Balanced and Performance

Asked 2026-12-20 (the Ally): Balanced is too weak for games and Performance runs too hot; the
player wants a step in between.

Today `host::profileWatts` (`src/host/power_profiles.cpp`) sets the sustained limit to a share of
the machine's maximum: Quiet a third, Balanced half, Performance all of it. On the Ally (30 W
maximum) that is 10, 15 and 30 W, so nothing lies between 15 and 30 W.

## Design

- One more profile between Balanced and Performance, at about three quarters of the maximum
  (about 22 W on the Ally), in the same rows and Guide menu as the others.
- It sets the platform profile and limits as the others do, through the root helper on the Ally
  and PowerStation elsewhere.
- Prove it on the Ally with I Am Fish: frame times against Balanced, and temperature and fan speed
  against Performance, read from Settings › Performance.

## Adaptive instead (2026-12-20, the Ally)

The player then floated another way: an adaptive mode that gives the game as much power as it
needs, held under a limit the player sets, in place of a fixed middle step. One reading of it:

- The player picks a ceiling: a power limit in watts, a temperature, or both.
- openSU raises the sustained limit while the game is held back (GPU busy, frame rate below its
  target) and lowers it while the game has headroom, never past the ceiling.
- Plugged in and on battery behave differently (2026-12-20, the Ally). Plugged in, power is not
  the constraint, so the limit follows heat: openSU raises performance while the APU is cool and
  backs it off as it nears the temperature ceiling. On battery the limit also weighs the drain,
  with its own lower ceiling. Switching between the two follows the charger as it is plugged or
  pulled.
- The ceiling is a temperature (agreed 2026-12-20: the complaint is heat, and a watt cap still runs
  hot in a warm room). Whether this replaces the fixed middle step or sits beside it is still
  open.
