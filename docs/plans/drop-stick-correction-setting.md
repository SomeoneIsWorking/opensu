---
id: 156
title: Take Stick correction out of the controls settings
status: done
created: 2026-12-02
---

# Take Stick correction out of the controls settings

Asked for 2026-12-02 (ROG Ally): the stick correction can be removed from Controls, since
calibration covers it now.

## To build

- Settings › Controls › Sticks (Stick correction, `sticks.correction`) and its Quick settings row go;
  calibration's measured centre, travel and trigger pull are the only correction.
- Saved `stickCorrection` settings are no longer read.

Status: built 2026-12-02. `app::StickCorrectionSettings`, `HallMode` and `PadSource::setHallTerms`
are gone; a calibration's measured pull is the one switch for `gamepad::HallTerms`.
