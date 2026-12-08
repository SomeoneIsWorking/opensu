---
id: 109
title: Top bar shows Epic and GOG unadded, and no Steam
status: resolved
created: 2026-11-27
updated: 2026-11-27
---

# Top bar shows Epic and GOG unadded, and no Steam

Status: fixed; shown on the Ally 2026-11-27: the top bar shows only Steam, ready (`launchers: steam=ready`).

Reported by the player (2026-11-27, Ally, 3c200b21): the top right shows Epic and GOG though they are not
integrated, and Steam is missing though it is.

Cause: `launcher_status.cpp:launcherBadges` took Steam's badge from the Steam client only, which
does not run when Steam comes through fumarole, and showed a store that needs a sign-in as failed
rather than not added.
