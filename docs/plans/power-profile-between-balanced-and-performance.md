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
