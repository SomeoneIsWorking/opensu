---
id: 73
title: A Gamescope convar set from the environment skips its callback
status: resolved
created: 2026-11-13
updated: 2026-12-23
---

# A Gamescope convar set from the environment skips its callback

Observed: `gamescope_log_framegen=debug` in Gamescope's environment logs `Overriding from
environment variable: gamescope.convars.log_framegen.value = debug`, but the framegen log stays at
its default level and no `show ... t=` lines appear (fork branch `opensu`, the same code at `a04d32dd`).

Cause: `main.cpp` runs each `gamescope_<name>=<value>` as the Lua `gamescope.convars.<name>.value =
<value>`, and `convar_script.cpp` binds `value` straight to `ConVar<T>::m_Value`, so the write
bypasses `ConVar::SetValue` and the convar's callback (the log level's setter) never runs.

A second fault sat before it, found 2026-12-23: the value went into that Lua line without quotes, so `debug` read a
global that does not exist and the convar got nil. Only `'debug'`, quoted by the caller, would have reached it.

Fix, in the fork: the script's `value` is a property whose setter is `SetValue` (f177d8a6), and the value in the
environment is text, set by the convar's `call` as the console sets it (852d21e2, `main.cpp`).

Shown 2026-12-23 (Fedora, a headless Gamescope for 2 s, lines of its `wlserver` log): 10 with nothing set;
`gamescope_log_wlserver=error` 10 before and 0 after, `=debug` 10 before and 12 after. The framegen log's
level is a convar of the same kind.
