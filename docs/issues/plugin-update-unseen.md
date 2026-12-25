---
id: 571
title: A plugin's update shows only after the library is read again
status: resolved
symptom: a program plugin's game has a newer version, and openSU offers no Update until it restarts, comes back to the front or the player picks Refresh library
state_items: [S028]
tags: [plugins, updates]
created: 2026-12-26
updated: 2026-12-26
---

Found 2026-12-26 in a hidden openSU with the recomps plugin's made-up game (550): the new version was out, and
nothing on the game's page said so until Refresh library.

`plugin::program::PluginLibrary` never asks to list again (`Provider::listAgainIn` stays empty), so its games are those
of the last whole reading of the library.

Fixed 2026-12-26: `PluginLibrary` lists again by itself, after the `again_after` seconds its plugin's list now may
say, six hours when it does not and ten minutes when it failed. Shown in the hidden openSU with the made-up recomp: its
page offered Update by itself, with nothing refreshed (`tools/plugin_run`, `program_test`).
