---
id: 508
title: A stage that comes back under another name is not found by remote play, input and the window list
status: open
symptom: the display gamescope-0 is not back yet; cannot reach Gamescope's input emulation at gamescope-0-ei
created: 2026-12-23
updated: 2026-12-23
---

# A stage that comes back under another name is not found

Seen 2026-12-23 on Fedora (0.7.2-740): the stage was stopped (507) and came back as `gamescope-1`, then `gamescope-3`.
The window list and remote play's input kept asking for `gamescope-0`: a stream to the MacBook was refused until openSU
restarted, and while another program's Gamescope held `gamescope-0`, openSU connected to that one.

Cause: `ShellSession` and `ShellApp` copy the stage's `display::GameDisplay` once at start (`gameDisplay_`), and every
holder, `session::Reconnecting` among them, opens the name it was given then. `session::GameStage::display()` has the
new names.

To do: the holders ask the stage for its present names.
