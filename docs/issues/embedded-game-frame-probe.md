---
id: 130
title: No probe shows an embedded Windows game's frame
status: open
created: 2026-12-01
updated: 2026-12-01
---

# No probe shows an embedded Windows game's frame

Found 2026-12-01 on the Mac by mac-rc: a Wine game embedded in Painted Wall's window (winemac, DXMT) is not
in `/frame.png`, so a check cannot see whether it reached its menu. The user's rule is to see the
screen through probes, never a screen capture; the control channel needs the embedded game's
frame.
