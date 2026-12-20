---
id: 289
title: The game stage does not start where no system Gamescope is installed
status: resolved
created: 2026-12-15
updated: 2026-12-15
---

# The game stage does not start where no system Gamescope is installed

Seen 2026-12-15 on the Ally after it moved to opensu-os (Fedora Kinoite 45, which has no Gamescope
package): openSU quit at start with "the game stage did not come up". `gamescope-stage.log` had
`Failed to start process "gamescopereaper": No such file or directory`.

Cause: the Gamescope fork starts each child through `gamescopereaper`, found by `execvp` on PATH
(`src/Utils/Process.cpp`, `SpawnProcessInWatchdog`). openSU staged and installed only the
`gamescope` binary. It worked before only because bazzite's own Gamescope package put a reaper on
PATH.

Fix: the fork (`ce9e9fd1`) runs the `gamescopereaper` beside its own executable when there is one,
else the one on PATH. openSU builds the reaper with the fork, stages it beside the staged
`gamescope` and installs both to `libexec/opensu` (`cmake/thirdparty/Gamescope.cmake`,
`cmake/Gamescope.cmake`).

Shown on the Ally, 2026-12-15: with this build installed, the log has "the stage is up:
DISPLAY=:2 WAYLAND_DISPLAY=gamescope-0", `libexec/opensu/gamescopereaper` runs as the stage's
reaper, and Home shows. The "no display mode for display 11" flood, about 120 lines a second
before 916657ff, did not come back: the log held 690310 such lines before this start and the same
count after it.
