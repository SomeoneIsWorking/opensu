---
id: 265
title: Calibrate on the check screen, in three steps a button moves through
status: open
created: 2026-12-08
---

# Calibrate on the check screen, in three steps a button moves through

Asked for 2026-12-08 (device not stated): the calibration and check screens can be combined, the
with-hall-effect correction removed, and three fixed steps kept: sticks, triggers, then sticks and
triggers, with the check screen shown throughout so calibration is visible live, and a
button press instead of a fixed timer moving to the next step.

## Design

- One screen: the check screen's live sticks and triggers show the whole time calibration runs,
  so the player sees each measurement take effect.
- Three fixed steps, the same on every pad: sticks, triggers, then sticks and triggers together.
  No "with hall effect" choice on the first step; the third step is always there.
- A button press moves to the next step instead of a timer.

## Reported after the first build

2026-12-08 (device not stated): check and calibrate are still two separate items, though combining
them was asked for. Devices › Controllers still lists Calibrate and Check as two rows; one row should
open the one screen.

## Built

`app/pad_calibration_flow` runs the steps on `app/pad_check_screen`, which takes its line and
buttons from the flow on every build (`PadCheckCard`). Each part's rest is measured while the
other part is swept (`gamepad::CalibrationCapture::still` and `sweep` by `PadPart`); a stick swept
before its rest is known rests where its sweep began, so the sticks show calibrated in the first
step. What is measured so far goes to the pads as it grows, so the preview is what games will get.
The trigger's pull applies on any pad whose calibration has one; the Ally-only offer is gone.

Shown on the Ally 2026-12-08 with its Xbox Elite 2 pad: Calibrate opens the check screen on "1 of
3" with the live sticks and triggers and one Next button; Next moves to step 3 and Done; B cancels
("Calibration cancelled: nothing changed") with `settings.json` unchanged. A full calibration needs
the player's hands on the pad.
