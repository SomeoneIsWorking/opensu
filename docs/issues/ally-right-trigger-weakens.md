---
id: 643
title: The Ally's right trigger reaches only half, and calibrated it hardly registers
status: investigating
symptom: The Ally's RT gives at most about 50% and gets weaker over time; calibrated at that, a press is hard to register in games like Astro Bot
state_items: []
tags: [gamepad, calibration, ally]
created: 2026-12-29
updated: 2026-12-29
---

# The Ally's right trigger reaches only half, and calibrated it hardly registers

Reported by the user 2026-12-29 on the Ally. The trigger's highest value has kept falling and is about half now. With the calibration
done at that value, a game such as Astro Bot only takes the press at the very end, which is hard to reach. The calibration should leave
some leeway, so that a full press counts as full before the measured end.

## Measured

From the Ally's own calibration logs, of 255:

| Date | RT pulled down | LT pulled down |
|---|---|---|
| 2026-12-12 | 212 to 226 | 255 |
| 2026-12-20 | 194 to 212 | 252 to 255 |
| 2026-12-28 | 126 to 154 | 242 to 248 |

The sensor itself gives less each week; that is the hardware, and no calibration stops it.

## Cause

`CalibrationCapture::measured` took nine tenths of the hardest pull as full. On 2026-12-28 that was 128, and several of the pulls right
after it ended at 126. It also left out a trigger that reaches less than half its range, which this one now does.

## Fix

Full is now four fifths of where the pulls usually end, not of the hardest, and a trigger counts as measured from a fifth of its range. The
28 December pulls give full at about 104. A calibration kept from before stays as it was: the trigger has to be calibrated once more.

Not covered: the trigger goes on weakening, so it will need calibrating again.

## Follow the trigger as it weakens

2026-12-29, Ally: the user has nobody in reach who would repair it, so openSU has to keep the trigger usable by itself.

- The pad's firmware offers no calibration to Linux: `hid_asus_ally` has only an inner and outer deadzone for the triggers, which scales
  the same reading openSU already scales.
- `TriggerFollow` moves a calibrated trigger's full travel after the pulls of each game. It takes what the farther reaching of the last two
  games gives, so a game played with light pulls does not move it. It goes no higher than the calibration, comes back up when the trigger
  reaches again, and stops at a third of the calibrated travel. A calibration by the player starts it afresh.
- It writes the calibration into openSU's settings, which the pad service reads again, so openSU OS needs no new image for it.

`trigger_follow_test` plays games with the Ally's own readings. Not tried on the Ally yet; `pads_test` cannot run there, as its box may
not open the node it makes. After a game there, `trigger-follow.json` in openSU's state folder shows what was heard.
