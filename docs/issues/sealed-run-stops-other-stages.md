---
id: 507
title: An openSU in a user namespace of its own stops every other openSU's stage
status: resolved
symptom: the stage ended (status 0); starting it again
created: 2026-12-23
updated: 2026-12-23
---

# An openSU in a user namespace of its own stops every other openSU's stage

Seen 2026-12-23 on Fedora: the installed openSU's stage was stopped at 21:52, 21:54 and 21:58, each time as the trailer's
recorder started an openSU in namespaces of its own (`tools/screenshots/offline.py`). After that it could not host
remote play (508). Another run's stage was stopped the same way.

Cause: `launch::OrphanedScopes` (`src/launch/orphaned_scopes.cpp`) took a scope as left behind when the program of the
pid in its name was not `opensu`. From another user namespace `/proc/<pid>/exe` may not be read, and an unreadable name
counted as a different program.

Fix: an owner that runs and whose program may not be read is left alone.
