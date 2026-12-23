---
id: 230
title: InputPlumber ignores the rumble gain
status: wontfix
created: 2026-12-06
updated: 2026-12-23
---

# InputPlumber ignores the rumble gain

Found 2026-12-06 on the ROG Ally while proving Vibration strength ([plan](../plans/vibration-strength.md)).

## Observed

openSU writes `EV_FF`/`FF_GAIN` to InputPlumber's Xbox Elite pad (`event18`); InputPlumber's
journal (debug) logs each as `Unhandled event: ... type: FORCEFEEDBACK, code: 96, value: 32767` and
the effects it uploads to the Ally's own pad (`evdev://event8`, `hidraw2`) keep their magnitudes.

## Expected

A game that reads the pad itself (desktop mode, no hold) rumbles at the Vibration strength, as on a
pad whose driver honours `FF_GAIN`.

## Cause

InputPlumber's xpad target (`inputplumber::input::target::xpad`) handles effect uploads, plays and
erases but not `FF_GAIN`, and passes no gain to its source devices.

## State

Games openSU holds the pads for are not affected: their rumble comes through the virtual pad
and is scaled before it reaches InputPlumber (shown: 0xc000/0x6000 arrived as 24575/12287 at 50%).
Proper fix, open: the root helper writes the gain to the Ally's own pad node (`event8`, root-only),
or InputPlumber honours `FF_GAIN` upstream (a third-party change: ask first).

## Gone with InputPlumber (2026-12-23)

openSU OS, which the Ally runs, has no InputPlumber (`rpm -q inputplumber`: not installed);
opensu-pads serves the calibrated pads there. Nothing openSU ships reads pads through InputPlumber
any more.
