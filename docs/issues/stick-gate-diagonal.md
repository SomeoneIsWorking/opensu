---
id: 267
title: A calibrated stick stops short on a diagonal and overshoots the circle near an axis
status: resolved
created: 2026-12-08
updated: 2026-12-23
---

# A calibrated stick stops short on a diagonal and overshoots the circle near an axis

The player, 2026-12-08, after calibrating on the new check screen (device not stated): the right
stick reaches the circle left and up but still not up-left, and held at about 350 degrees it goes
past the circle.

Expected: after calibrating, the right stick reaches the circle all round and never goes past it.

## Cause

`gamepad/pad_calibration.cpp:stickValue` maps each axis on its own, from its rest to its two
ends. That makes the axis-aligned box of the stick's travel the unit square, so a gate that is not
the circle that box implies stays that shape: on the Elite 2's right stick (saved axes 3:
[-25252, 2541, 31860], 4: [-28806, -1, 31784]) the up-left diagonal ends inside the circle and the
directions near an axis, where one axis clamps at its end while the other still grows, end
outside it. No per-axis mapping can fix a gate's shape.

## Fix

`CalibrationCapture` keeps the sticks step's readings and measures each stick's reach in
`gateDirections` (32) directions over the mapped axes (`PadCalibration::gates`, saved as
`leftGate` and `rightGate`). `PadTranslator::correctedSticks` scales the stick by the reach in the
direction it points (`ontoCircle`) and keeps it inside the circle, after the trigger's pull is
taken off. A calibration from before this has no gate and needs Calibrate again.
`pad_translator_test`'s `aGateBringsTheStickOntoTheCircle` sweeps a stick short by 0.2 at 135
degrees: pushed to its edge it reads 0.98 or more there, at 350 degrees and at 0, and never past
the circle.

To be shown on the player's pad: Calibrate again, then turn the right stick round its edge on the
check screen.

The player, 2026-12-09 09:43 (Ally, Elite 2 on the check screen) pointed at the sticks. The
screen showed both dots past the circle: the left near straight up, the right a little below
straight right. The Elite 2's saved calibration was still the one from before the gate
(axes 3: [-25252, 2541, 31860], 4: [-28806, -1, 31784], no `leftGate` or `rightGate`;
settings.json last written 01:36), so what it showed is this issue as it was before the fix. It
needs Calibrate run once on the new build.

The player, 2026-12-09 09:46 (Ally, Elite 2, recalibrated at 09:44 with both gates saved): "look
at LS" and even though it reaches fully right and fully down, it falls short between them over a quarter circle.

Cause: the third step measured a pull of -0.05 on the Elite, and any measured pull turns on the
hall correction's terms (`PadTranslator::hallInForce`), whose 0.15 left deadzone
`gamepad/hall_correction.cpp:applyDeadzone` took out and stretched back on each axis apart. That
brings a full diagonal in to 0.93 while each axis still reaches its end, and it ran before the
gate, which was measured without it. Fix: the deadzone is round and stretched along the stick's
direction, and the translator takes the pull off, then applies the gate, then the deadzone
(`unpulled`, `ontoCircle`, `deadzoned`). `pad_translator_test`'s
`aMeasuredPullKeepsTheDiagonals` pushes a diagonal fully with a pull of -0.05 measured: radius 1.

The player, 2026-12-09 09:50 (Ally, Elite 2): the triggers need softening; after calibration RT has
to be pulled too hard to reach its end, and calibration should leave some leeway. A trigger's end was its farthest pull brought in by 3% (`endReach`), so full travel
needed nearly a full pull. Now its end is 90% of its swept travel (`triggerReach`); the sticks
keep 97%. It takes effect at the next Calibrate.

The player, 2026-12-09 09:55 (Ally, Elite 2, after efd0eaa3): the left stick still weakens at about
190 degrees. `/state` now carries the check screen's readings (`padCheck`) to measure it.

The player, 2026-12-09 10:00 (Ally): calibration should record every value, then the player
recalibrates and the readings are read. The check screen now
writes every reading to `<state dir>/calibration/<pad>-<time>.csv`.

The player, 2026-12-10 (Ally, Elite 2) recalibrated at 14:13.
Its readings are `ally:~/.local/state/opensu/calibration/Microsoft-X-Box-One-Elite-2-pad-20261210-141313.csv`.

Read from that file (left stick; directions are SDL's, 0° right and 90° down, 32 gate directions):

- Up-left (214° to 236°): both sweeps reached 1.27 to 1.30 of the axis ends, a median of 1.20 to
  1.22 across their readings, so the saved gate there is 1.23 to 1.26. Circling in the check after
  saving reached 1.09 to 1.17 there, so the output topped out at 0.89 to 0.93 of full.
- Down-left (101° to 135°): gate 0.94 to 0.96, the check reached 0.90 to 0.92, so the output was
  about 0.95.
- Everywhere else the check reached full output.
- The stick's left and up travel passes the axes' ends: raw x and y read -32768 for much of that
  side, so up-left is where both axes clip and the reach depends most on how hard the stick is
  pushed into the corner.

Cause, as far as the readings show: `gamepad/pad_calibration.cpp` `CalibrationCapture::measuredGate`
takes each direction's farthest swept reading, and in the sweeps the stick went farther up-left than
in the check's circling. Not yet known: whether the check's pushes up-left were as hard as play
pushes them, which decides whether the gate should come from a softer reach than the sweep's.

The player, 2026-12-10 (Fedora): fix the calibration rather than argue about it, with a machine-learned
one if need be.

## Fix (2026-12-10)

`CalibrationCapture::measuredGate` no longer takes a direction's farthest swept reading: its reach
is the median of that direction's readings within 0.9 of the farthest (`rimShare`), where the stick
rests when pushed, brought in to 0.88 (`stickReach`) as the triggers are to 0.9. Run over the
14:13 log's sweeps, every direction the check pushed to then reaches full output (it was down to
0.86 up-left and down-left with the old rule; a fitted model is not needed for this). `pad_translator_test`
sweeps a stick that is forced past its rim up-left now and then; a push to the rim there reaches
the circle. It takes effect at the next Calibrate; not yet calibrated with it on the Ally.

Asked 2026-12-10 (Fedora): the calibration screen should update live, to show whether the stick
is being calibrated correctly.

The check screen now shows it live: each stick's circle draws a line at the farthest the stick has
played in each of the gate's 32 directions (`gamepad::StickReach`), and the card names each stick's
weakest direction and its percentage once the stick has been round three quarters of them. The
trace starts fresh at each step and when Done saves, so the check right after calibrating shows what
the new calibration gives. Not yet seen on the Ally: it needs a stick turned there.

## Shown on the Ally (2026-12-20)

The player calibrated the Ally's own pad with this rule. In the readings the check screen kept
(`calibration/ASUS-ROG-Ally-Gamepad-20261220-140415.csv`), both sticks reach 1.00 of the circle in
all 32 directions once calibrated and never pass it; the calibrations of 2026-12-12 and the check of
2026-12-17 read the same.
