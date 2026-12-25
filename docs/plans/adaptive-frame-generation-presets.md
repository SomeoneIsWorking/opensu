---
id: 568
title: Frame generation is chosen as adaptive, up to 2x, 3x or 4x
status: done
created: 2026-12-26
---

# Frame generation is chosen as adaptive, up to 2x, 3x or 4x

Asked 2026-12-26 (device not stated): a "Smooth 60" choice is of no use. What is wanted follows what the
game puts out and what the screen can show, and never shows more than a chosen number of frames for each
real one: 2x, 3x or 4x. 2x is the one the user prefers: from 30 fps, 3x and 4x bring too many flaws, and
from 60 fps more than 2x is not needed.

## Design

- The choices are Off, Adaptive up to 2x, up to 3x, up to 4x, and Custom. Smooth 60 and Match display go:
  the first had a fixed target, the second was up to 4x under another name.
- Each adaptive choice fills towards the screen's refresh rate and stops at its limit. A game already at
  the refresh rate gets nothing generated.
- A kept Smooth 60 becomes up to 2x, a kept Match display up to 4x.
- Where the limit cannot reach the refresh rate (45 fps at up to 2x on a 120 Hz screen) the pacer already
  steps evenly through the motion at the limit and shows each frame at the refresh nearest its time.
