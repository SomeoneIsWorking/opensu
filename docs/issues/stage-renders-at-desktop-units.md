---
id: 292
title: On a scaled desktop, games render at the desktop's units instead of the screen's pixels
status: resolved
created: 2026-12-15
updated: 2026-12-15
---

# On a scaled desktop, games render at the desktop's units instead of the screen's pixels

Found 2026-12-15 on Fedora while tracing the remote FSR picture (issue 284). The TV runs
3840x2160 at KDE's 250% scale (`kscreen-doctor -o`: Geometry 1536x864, Scale 2.5). openSU's stage
started at 3840x2160, but the log said "the screen is 1536 x 864". Every game was then sized for
1536x864: a local game rendered at 40% of the TV's pixels per side, and a guest's screen was fitted
into 1536x864.

Cause: `display::displayOutput` (`src/display/output.cpp`) gave SDL's mode in the desktop's units,
with the pixel density beside it. Only `session::readMonitor`, which sizes the stage, multiplied it
out. `ShellApp::run` handed the bare units to `GamePresentation::setScreen`. The Devices tab's
Display line and the refresh checks read the same value.

Fix: `displayOutput` gives the mode in pixels (units times SDL's pixel density), so every reader
gets pixels. `readMonitor` no longer converts.

Shown on Fedora, 2026-12-15, in a test window:
- the log has "the stage starts at 3840x2160" and "the screen is 3840 x 2160";
- the stage's Xwayland, with Tomba! Classic Collection running, reports 3840x2160 (`xdpyinfo`);
- Tomba's Game settings › Resolution and upscaling reads "Full: 3840 x 2160", and the Resolution
  sheet says "Full: 3840 x 2160, the default" (`scratch/res4k/`, reached through `/details/settings`
  and `/screen/pick`).
