---
id: 489
title: "`opensu games add` lists a shortcut's game again each time"
status: resolved
symptom: adding the same .desktop file twice makes two entries of one game
state_items: [S001]
tags: [library, cli]
created: 2026-12-23
updated: 2026-12-23
---

Found on 2026-12-23 by a script that adds its game at every install.

## Cause

`own_games_command.cpp` `add` looked for the file it was given among the records. A shortcut's entry keeps the program
the shortcut starts, so the shortcut's own path never matched.

## Fix

The entry the file stands for is made first, and one that starts the same program, with the same arguments, command
and folder, is kept (and retitled when a title is given). A program added by itself stays another game than a shortcut
that starts it with arguments. `own_games_command_test` adds a shortcut to a program twice.
