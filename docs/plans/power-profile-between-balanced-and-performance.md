---
id: 387
title: A power profile between Balanced and Performance
status: in-progress
created: 2026-12-20
updated: 2026-12-23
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
- Plugged in and on battery each have their own profile, which the player picks; they may pick
  the same one for both (2026-12-20, the Ally). openSU switches between the two as the charger is
  plugged in or pulled.
- A profile is a ceiling plus how the limit moves under it. The ceiling is the player's to set,
  in watts within what the machine allows; the player's examples use 30 W:
  - fixed: 30 W, unbound;
  - dynamic by demand: up to 30 W, raised while the game is held back and lowered while it has
    headroom;
  - dynamic by heat: up to 30 W, raised while the APU is cool and backed off as it nears the
    temperature ceiling.
- Only laptops and handhelds get power profiles (2026-12-20, the Ally): a desktop PC has no power
  settings and runs on the kernel's defaults.
- They sit beside the fixed Quiet, Balanced and Performance steps (decided 2026-12-23): those need
  nothing set.

## Progress

- 2026-12-22: the fixed step is built as Balanced+, beside the others in Settings and Quick settings
  (`host::balancedPlus`): the platform's Balanced profile, its fan curve included, with three
  quarters of the maximum as the sustained limit (22 W on the Ally) and the slow and fast limits in
  proportion. The root helper needs no new version. The limit in force tells it from Balanced, so
  it reads back as Balanced once the firmware has reset the limits ([242](../issues/armoury-limits-reset-after-set.md)).
- Left to show, on the Ally: `POST /quick/open`, then `POST /quick/row` with `system.powerProfile 1`
  from Balanced; the row reads Balanced+ and Settings › Performance's sustained limit 22 W. Then I
  Am Fish on each step, for frame times, temperature and fan speed.

## A profile each for charger and battery (2026-12-23)

On a machine with a battery the Power profile row is for how it is powered now, and a second row in
Settings › Performance (On battery, or When plugged in) picks the other; "The same" until the player
picks one for the battery. `app::SystemControls::poll` changes to it within five seconds of the
charger going in or out.

## On the Ally (2026-12-23)

A hidden run there offers Balanced+, and Settings › Performance has On battery beside it with the
limits it works out to (22, 32 and 39 W on Balanced+).

## Fixed limit and Adaptive (2026-12-23)

Two more steps, on a machine that gives a range for its limit, one ceiling each for the charger and
the battery (`app::PowerControl`):

- Fixed limit holds the watts the player sets (Limit).
- Adaptive starts at the least and every five seconds raises the limit by 3 W while the chip draws
  all it may, up to At most; it lowers it to 3 W over the draw once 6 W are unused, and by 2 W while
  the processor is over Warmest (70 to 95 °C, or no limit). The draw at the limit is what tells that
  a game is held back: a game held by its own frame cap leaves the rest unused.

Both run on the platform's Balanced, its fan curve included. `power_governor`, `system_controls` and
`power_profiles` cover the steps, the rows and what reaches the root helper.

Left: played on the Ally with Adaptive and with the charger pulled, for the frame times, temperature
and fan speed above.
