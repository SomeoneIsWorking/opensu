---
id: 511
title: A Wine prefix's start is called late when it left its server running
status: resolved
symptom: Wine did not start in time after 20 ms
created: 2026-12-23
updated: 2026-12-24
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

Fix: the keeper writes the program's wait status as the event that it ended, and the launcher takes it as the exit
status at once (`Keeper::keeperRunning`), as the systemd scope and the macOS process group do. The login session's wait
for its Gamescope (`CompositorSession::runOnce`) reads the same status, so there too a crash is seen while something it
started runs on.

Checked by `tests/launch/process_launcher_test.cpp` (a program that ends with 3 and leaves one running), and by
`tests/launch/handoff_test.cpp` where there is no systemd user manager: both failed before.
