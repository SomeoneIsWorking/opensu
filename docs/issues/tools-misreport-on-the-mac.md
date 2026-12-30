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
3. A second `tools.package macos` run compiled all 1098 steps again after a change of one test and some
   Python, and not through ccache. The cause is not found; `ninja -d explain` in the tree after such a
   run names what is stale.
