---
id: 672
title: Make default is not under More
status: resolved
symptom: On the Ally Toy Story 2's page offers no way to make the Revamped port the default; the page has no More
state_items: []
tags: [details, versions]
created: 2026-12-31
updated: 2026-12-31
---

# Make default is not under More

Reported 2026-12-31 on the Ally. The row was in Game settings under Versions since [616](installed-versions-hidden-under-more.md), which also
leaves More out where nothing can be installed or uninstalled: here two discs and the player's own port. The player looks for it in More.

## Fix

`ui::detailsOf` puts Make default for each other installed version first in More, so More is there whenever a game has two; it is gone from
Game settings. Tests: `game_details`, `details_page_flow`. Not seen on the Ally yet.
