---
id: 464
title: The AppImage and Android builds use every core whatever they are told
status: resolved
created: 2026-12-23
updated: 2026-12-23
---

# The AppImage and Android builds use every core whatever they are told

Found 2026-12-23 (Fedora), after a container build of fumarole's ran the PC out of memory:
`tools/check/cmake.py:DEFAULT_JOBS` counted the cores whatever the caller asked for in
`CMAKE_BUILD_PARALLEL_LEVEL`, and the AppImage build could not see the variable at all, since its container was not
given it.

## Fix

`DEFAULT_JOBS` is the variable's value when it is set, the AppImage's container is handed the variable, and the
Android prefix build uses the same number. The caller sets the variable: the build queue (`build_turn.py --jobs N`)
only sets N cores aside and passes nothing on.

Checked 2026-12-23: with the variable at 4, a build inside the AppImage's container counts 4 jobs; without it, 16.
