---
id: 607
title: A hidden game run copies games into its test home and leaves them behind
status: resolved
symptom: scratch/game-run holds a home with a whole game in it after a run
state_items: []
tags: []
created: 2026-12-29
updated: 2026-12-29
---

# A hidden game run copies games into its test home and leaves them behind

Reported 2026-12-29: the repository's folder had grown to 26 GB, 9.8 GB of it one test home with a copied game in
`scratch/game-run/`. `tools.game_run` has to read games and prefixes where they are, and remove its folder when it ends,
stopped runs included.

Resolved 2026-12-29. `tools/game_run/copied_home.py` and its two neighbours copied the prefixes and, for GOG and Steam
games, the game itself. They are gone, and so is `--copy`: every run now goes through `tools/game_run/apart.py`, which reads
the player's files where they are in a mount namespace and keeps the run's writes in `scratch/game-run/run-<pid>`. The
folder goes when the run ends or is stopped, and a killed run's goes at the next start with the processes it left.
Tested with a small made-up home (`tools/game_run/test_apart.py`). A file a run itself writes into is the one thing still
copied, by the overlay, for as long as the run lasts.

Fixed the same day: no game started in the first version, as Gamescope's X server refused `/tmp/.X11-unix`, whose owner
looks like nobody's in the run's user namespace. A run now has a socket folder of its own there. Shown with a Game Boy
Advance game on the Ally: played, saved and closed, played again, the player's save unchanged and nothing left behind. A
Windows game of 6 GB run by fumarole from another drive left its folder as it was: the saves Steam Cloud brought went
with the run.

A second fault the same day: a mount inside a home folder or drive, such as a disc image another program holds, stopped
every run with "mount overlay: Invalid argument", as the kernel overlays no folder that has one. Such a folder is now
read-only and the folders in it are kept apart one by one.
