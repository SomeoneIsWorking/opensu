---
id: 252
title: The game stage did not come up on a quick restart (Ally)
status: open
created: 2026-12-08
updated: 2026-12-08
---

# The game stage did not come up on a quick restart (Ally)

Seen 2026-12-08 on the Ally by the agent (not the player): Painted Wall started at 15:27:34, two
seconds after the previous instance was stopped, and stopped itself at 15:27:46 with "stopped by an
error: the game stage did not come up". The stage's Gamescope log ends with Xwayland's "(EE) could
not connect to wayland server", after "Running compositor on wayland display 'gamescope-0'" and
"Starting Xwayland on :2". The next start, half an hour later, brought the stage up in 0.8 s.

Not reproduced. A lead to check first: whether the previous stage's `gamescope-0` socket or
Xwayland's `:2` lock was still there when the new stage took the same names.
