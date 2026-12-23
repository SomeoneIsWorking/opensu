---
id: 511
title: A Wine prefix's start is called late when it left its server running
status: open
symptom: Wine did not start in time after 20 ms
created: 2026-12-23
updated: 2026-12-23
---

# A Wine prefix's start is called late when it left its server running

Where games are held by openSU's own keeper (no systemd user manager), a game in a shared Wine prefix can be refused with
"Wine did not start in time" some 20 ms after its start, though the start ended well. Seen 2026-12-23 in the `handoff`
test in the Ally's build container; not seen in play.

Cause: `launch::SharedSessions::start` waits until the started program ends and then reads `ProcessLauncher::exitStatus`.
Under the keeper (`Keeper::startedRunning`, `src/launch/process_launcher_keeper.cpp`) the end of the started program
comes as an event that carries no status; the status is known only once the keeper itself ends, which it does with the
last process of the group. A start that leaves the wineserver running therefore has ended with status -1, which
`SharedSessions::start` takes for a start that is still going.

Proper fix: the keeper tells how the started program ended with the event that it ended, and `startedRunning` hands it
on, as the systemd scope and the macOS process group do.
