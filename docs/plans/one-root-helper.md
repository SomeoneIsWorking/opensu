---
id: 504
title: One power helper, never a second beside it
status: done
created: 2026-12-23
---

# One power helper, never a second beside it

Asked by the user on 2026-12-23 while the Ally's power helper was replaced: a newer power helper takes the place of
the old one and never stands beside it. Lights, power and the login session are separate things and need no merging.

What holds: the installer writes the new version over `/usr/local/libexec/opensu-root-helper`, so there is one. A new
power task is a command of that helper, not a new script.
