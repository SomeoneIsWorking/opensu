---
id: 252
title: The game stage did not come up on a quick restart (Ally)
status: resolved
created: 2026-12-08
updated: 2026-12-25
---

# The game stage did not come up on a quick restart (Ally)

Seen 2026-12-08 on the Ally by the agent (not the player): openSU started at 15:27:34, two
seconds after the previous instance was stopped, and stopped itself at 15:27:46 with "stopped by an
error: the game stage did not come up". The stage's Gamescope log ends with Xwayland's "(EE) could
not connect to wayland server", after "Running compositor on wayland display 'gamescope-0'" and
"Starting Xwayland on :2". The next start, half an hour later, brought the stage up in 0.8 s.

The leftover-socket lead does not hold: the previous stage had ended four seconds before (`the stage ended (status 0)` at
12:27:31 UTC), and the new one took `gamescope-0` and `:2`. The log's times show a machine busy with something else: the
stop took 3.7 s, asking systemd for a scope 0.7 s, and Xwayland was still starting when openSU ended it.

## Cause

`app::openStage` (`shell_session_gamescope.cpp`) waited a fixed 10 s for the stage and then ended it, whether it was
starting slowly or could not start at all. A slow one lost its start; a broken one, given up after four tries in under a
second (seen on 2026-12-06 and 2026-12-23), was still waited for.

## Fix (2026-12-25)

`GameStage::waitForDisplay` ends as soon as the stage's keeper gives up, and a stage that is still starting gets 60 s.
`game_stage_test` starts one that cannot run.
