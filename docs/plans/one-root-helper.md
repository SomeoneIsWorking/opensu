---
id: 504
title: One root helper instead of several
status: in-progress
created: 2026-12-23
---

# One root helper instead of several

Asked by the user on 2026-12-23 while the Ally's power helper was replaced: openSU should not gather root helpers; the
ones that belong together become one.

## Today

- `opensu-root-helper` (stick lights, power, remote logins) with `install-root-helper.sh` and its sudoers rule.
- `opensu-session-select` (which session starts next) with `install-session.sh`, its own rule and its own password
  prompt.

## Design

- One root-owned script, `opensu-root-helper`, with the session switch as one of its commands; one installer, one
  sudoers rule, one password prompt that covers all of it. A new root task is a command there, never a new script.
- The session entry files are placed by the same installer.
- Installing takes away the selector, its rule and its old names, so a machine that had both ends with one.
- An older helper goes on doing what it knows. openSU offers the newer one in one place only.
