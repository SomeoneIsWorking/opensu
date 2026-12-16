---
id: 325
title: A killed hidden run leaves its folder of the player's files in the runtime dir
status: resolved
created: 2026-12-16
updated: 2026-12-16
---

# A killed hidden run leaves its folder of the player's files in the runtime dir

Seen 2026-12-16 on Fedora: `/run/user/1000/opensu/` held `hidden-1350752`, `hidden-3058487` and
`hidden-463298`, the copies of the player's files of hidden runs that no longer run.

Expected: a hidden run's folder goes with the run (`app::PlayerFiles` says so), and one left by a
run that died is removed when the next openSU starts, as the stage's reports are
(`session::removeLeftReports`).

Owner: `src/app/player_files.cpp`, which makes the folder at start. A hidden run that is killed,
or whose display dies (Xlib's fatal I/O handler exits the process), never runs `~PlayerFiles`.

Fixed: a hidden run first removes the `hidden-<pid>` folders whose pid is no longer a live openSU
(`PlayerFiles::removeLeftCopies`, through `launch::OrphanedScopes::leftBehind`). Where there is no
/proc to tell a live openSU, `leftBehind` now names nothing, so no live run's folder is taken.

Shown 2026-12-16 (Fedora, `scratch/i325/`): a hidden run in a headless Gamescope logged `removed
hidden-1350752`, `hidden-3058487` and `hidden-463298, left by a hidden run that died`, and
`/run/user/1000/opensu/` then held only its own `hidden-3903118`.
