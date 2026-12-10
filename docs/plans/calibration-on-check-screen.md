---
id: 265
title: Calibrate on the check screen, in three steps a button moves through
status: open
created: 2026-12-08
---

# Calibrate on the check screen, in three steps a button moves through

Asked for 2026-12-08 (device not stated): "[quote removed]"
with hall effect" correction and have just fixed 3 steps, sticks, triggers and sticks and
triggers and show the check screen in the meantime so we can see calibration live and instead of a
fixed timer we press a button to go to next step".

## Design

- One screen: the check screen's live sticks and triggers show the whole time calibration runs,
  so the player sees each measurement take effect.
- Three fixed steps, the same on every pad: sticks, triggers, then sticks and triggers together.
  No "[quote removed]" choice on the first step; the third step is always there.
- A button press moves to the next step instead of a timer.

## Reported after the first build

2026-12-08 (device not stated): "[quote removed]"
. Devices › Controllers still lists Calibrate and Check as two rows; one row should
open the one screen. Now one Calibrate row per pad opens the screen in its check state, with
Calibrate on it.

Then: "I can't even open those menus now". `app/pad_calibration_flow.cpp:PadCalibrationFlow::run`
refused while its screen was thought open, and only the screen's own buttons and B let go of it, so
a screen closed from outside (Home, Guide) left Calibrate unable to open until a restart. The flow
now lets go of a screen something else closed (`forgetClosed`, on `run` and every frame), putting
the saved calibrations back if it was measuring. To be shown on the Ally once its game ends.

## Built

`app/pad_calibration_flow` runs the steps on `app/pad_check_screen`, which takes its line and
buttons from the flow on every build (`PadCheckCard`). Each part's rest is measured while the
other part is swept (`gamepad::CalibrationCapture::still` and `sweep` by `PadPart`); a stick swept
before its rest is known rests where its sweep began, so the sticks show calibrated in the first
step. What is measured so far goes to the pads as it grows, so the preview is what games will get.
The trigger's pull applies on any pad whose calibration has one; the Ally-only offer is gone.

Shown on the Ally 2026-12-08 with its Xbox Elite 2 pad: Calibrate opens the check screen on "1 of
3" with the live sticks and triggers and one Next button; Next moves to step 3 and Done; B cancels
("[quote removed]") with `settings.json` unchanged. A full calibration needs
the player's hands on the pad.

The player, 2026-12-08 23:30 (Ally): every step looked undermined. The openSU they
were running (`app-opensu@…`, pid 420928) started at 23:14, before fa5aa333 was installed
(23:20) and 1c9f63c8 and 04d5eb09 (23:29), so it showed none of them: two rows, no Rainbow, the
screen that would not reopen. Installing replaces the file only; a running copy keeps the old
build until it is started again, and the player's own copy is not restarted for them.
