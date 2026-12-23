---
id: 440
title: openSU stops at its start on a machine with a Steam folder
status: resolved
symptom: 'openSU closes right after it starts; its log ends with "stopped by an error: std::bad_alloc"'
state_items: []
tags: [achievements, crash]
created: 2026-12-23
updated: 2026-12-23
---

# openSU stops at its start on a machine with a Steam folder

Seen 2026-12-23 on Fedora in a hidden run of main at de97b8979, three starts of three.

Cause: `src/app/shell_app.cpp:ShellApp::achievementFolders` looped over `Library::discover(...).roots()`, a
reference into a `Library` that no longer existed. It came with the achievements (b1e1e574b).

Fix: the `Library` is kept for as long as its folders are read.

Shown 2026-12-23: the same hidden run on the merged tree starts, launches a game and closes it.
