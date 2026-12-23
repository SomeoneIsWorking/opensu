---
id: 464
title: The AppImage and Android builds use every core whatever the build queue allows
status: resolved
created: 2026-12-23
updated: 2026-12-23
---

# The AppImage and Android builds use every core whatever the build queue allows

Found 2026-12-23 (Fedora), after a container build of fumarole's ran the PC out of memory: the build
queue gives a build its share of cores in `CMAKE_BUILD_PARALLEL_LEVEL`, and
`tools/check/cmake.py:DEFAULT_JOBS` counted the cores instead. The AppImage build could not see the
variable at all, since its container was not given it.

## Fix

`DEFAULT_JOBS` is the variable's value when it is set, the AppImage's container is handed the variable,
and the Android prefix build uses the same number.
