---
id: 649
title: Three tool defects met on the Mac
status: open
symptom: /details/row answers 200 for a row that is not there; tools.game_run ends on macOS before --help; the Mac tree compiles every file again on a second package run
state_items: []
tags: [tools, macos, control-channel]
created: 2026-12-30
updated: 2026-12-30
---

# Three tool defects met on the Mac

Found 2026-12-30 while looking at openSU on the Mac.

1. `POST /details/row` answered 200 with the row's name for a row its page does not have
   (`Slay the Spire > nope`). `shell_probes.cpp` handed any name to `DetailsController::run`, which
   drops one it does not know. It asks `DetailsController::hasRow` first now and answers 404. Written,
   not built yet.
2. `tools.game_run` ended on macOS before `--help`: `apart.py` read Linux's `os.ST_NODEV` and its like
   when loaded. The flags are named by value now, `--help` answers everywhere, and a run is refused
   outside Linux with the reason.
3. A second `tools.package macos` run compiled every step again, and not through ccache. The tree's
   `.ninja_deps` holds one bad record (path 6504 where 6523 was due), which two ninja processes
   writing at once would leave; which two is not known. Ninja 1.13.2 recovers by cutting the file
   behind the bad record, not before it, so each load stops there again, drops all that the last build
   appended, and calls those outputs stale. It says only `premature end of file; recovering`.
   `ninja -t recompact` writes the file anew without the record, and the warning is gone.
   `tools.check.cmake.build` runs it before a build: shown on Linux with Ninja 1.13.2 and a tree of one
   file whose log was given such a record, which was rebuilt at every run until then and once after. The Mac
   tree compiles through ccache now. On the Mac at cd3d43884 a package run after the pull compiled 5
   files, and the next one, with nothing changed, none.
