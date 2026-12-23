---
id: 394
title: A single game folder cannot be removed
status: resolved
symptom: Settings › Library adds game folders but only forgets all of them at once
state_items: [S045]
tags: [settings, library]
created: 2026-12-22
updated: 2026-12-23
---

# A single game folder cannot be removed

Reported 2026-12-22 (Fedora): the home folder was added as a game folder by mistake, and nothing in openSU takes one
folder out again.

Cause: `src/app/settings_controller.cpp` listed every game folder in one line and offered only Forget game folders,
while ROM folders had a Remove row each.

Fix: `GameFolderSettings` (`src/app/game_folder_settings.*`) owns the section and gives each folder a Remove row, which
asks first and touches no file. The mistaken folder was taken out of the running openSU through `POST /settings`.

Shown 2026-12-23 in a hidden run on Fedora, 0.7.2-619 with two game folders: Settings › Library lists each
with its own Remove row.
