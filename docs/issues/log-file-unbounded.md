---
id: 323
title: openSU's log file grows without a bound
status: resolved
created: 2026-12-16
updated: 2026-12-16
---

# openSU's log file grows without a bound

Seen 2026-12-16 on the Ally: `~/.local/state/opensu/opensu.log` was 1.7 GB (19.5 million lines,
from 2026-12-10). Most of it was "no display mode for display 6: Invalid display", twice per
frame, from builds before 505552381, which logs a display that stops answering once per run. The
last such run was 2026-12-15 21:31; that one logged it once.

Expected: the log keeps recent history in a bounded size.

Cause: Lucent's file output (`lucent::set_log_outputs`, src/log.cpp in Lucent) only appended, and
`main` named `opensu.log` with no bound, so any repeating line filled the disk.

Fix: Lucent's `LogOutputs::max_bytes` (Lucent 0b3aac7a). At that size the file becomes `<file>.1`,
replacing the one before, and a fresh file starts, also at the first line when it is already
that large. openSU bounds `opensu.log` at `config::logFileBytes` (32 MiB), so the log and
`opensu.log.1` stay under 64 MiB.

Shown 2026-12-16 on the Ally (0.7.2-179 with Lucent 0b3aac7a): at openSU's first line the 1.7 GB
`opensu.log` became `opensu.log.1` and a new 9 KB `opensu.log` began. `opensu.log.1` was then
deleted.
