---
id: 352
title: Joy-Cons as one pad in a pair, or each half held sideways
status: in-progress
state_items: S003
created: 2026-12-18
updated: 2026-12-23
---

# Joy-Cons as one pad in a pair, or each half held sideways

Decided 2026-12-18 (Ally), after [issue 351](../issues/joy-cons-not-read.md): Joy-Cons work both
ways, as on a Switch. A left and a right half together make one full pad; a half on its own is a
small pad of its own, held sideways.

## To build

- A Joy-Con half is known as one (hid-nintendo's `Joy-Con (L)`/`Joy-Con (R)` ids, 057e:2006 and
  057e:2007, and the knockoffs that carry them) instead of failing `PadCapabilities::isGamepad`.
- Joined by default (the player, 2026-12-18): a left and a right half that are both connected make
  one pad without being asked; a half with no partner is a sideways pad until one comes.
- Changed as on a Switch from the pads: SL and SR pressed together on a joined half splits it off
  as a sideways pad; L and R pressed together on two sideways halves joins them again.
- openSU also has a control of its own that splits a joined pair or joins two halves (the player,
  2026-12-18), so the choice can be made or changed from openSU as well as from the pads.
- A joined pair is one controller everywhere: openSU's menus, its virtual pad for games, opensu-pads'
  service pad, calibration and mapping keyed as one pad, gyro from either half.
- A sideways half turns its stick and face buttons a quarter turn, so it plays like a small pad;
  SL and SR are its shoulders.
- Either half leaving ends the pair; the half left waits to be chosen again.
- How to check: on the Ally with the player's knockoff Joy-Cons, L + R joins them and openSU's
  focus moves with either half's controls; SL + SR on one half makes it a pad of its own, its
  stick moving the focus held sideways.

## Built (2026-12-18)

- `gamepad/joycon_layout` maps each half's events: joined, both halves as they are with SL/SR
  dropped; alone, turned a quarter with SL/SR as the shoulders, minus or plus as Start and capture
  or Home as Guide.
- `EvdevPads` takes a Joy-Con half as a pad, joins a new half to a lone other half, and when one
  half of a pair leaves plays the other sideways. The shell reads Joy-Cons itself: opensu-pads
  does not serve them (`EvdevDevice::servable`), as with Wii Remotes, so programs outside openSU
  get no calibrated service pad for them.
- Covered by `pads_test` ("joined with a left half, the d-pad and the face buttons are upright").

Not built yet: splitting and joining from the pads (SL + SR, L + R) and from a control in openSU.

## Splitting and joining (2026-12-23)

Built: SL and SR held together split a pair into two sideways pads, L and R held together join two
halves, and Devices › Controllers has a row for each (`joycons.split:`, `joycons.join:`). A split
stays until the halves are joined again. `joycon_layout` and `devices_controller` cover both.

Left: once with the player's own Joy-Cons, by the buttons and by the row.
