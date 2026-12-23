---
id: 504
title: Related root tasks share one helper
status: done
created: 2026-12-23
---

# Related root tasks share one helper

Asked by the user on 2026-12-23 while the Ally's power helper was replaced: openSU should not gather root helpers; the
ones that belong together become one. Switching the login session does not belong with the power limits and the stick
lights, so its script stays on its own (their correction the same day).

What holds:

- `opensu-root-helper` is the one for the handheld's hardware: stick lights, power profile and limits. It also stops
  remote logins for Agent access. A new root task of that kind is a command there, not a new script.
- `opensu-session-select` only chooses the session that starts next.
