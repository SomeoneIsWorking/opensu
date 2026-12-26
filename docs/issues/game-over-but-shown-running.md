---
id: 574
title: A game closed by its own quit stays shown as running
status: open
created: 2026-12-26
updated: 2026-12-26
---

# A game closed by its own quit stays shown as running

Status: open.

Reported by the player (2026-12-26, Fedora desktop, 0.7.2-974-g027c7b17d): after quitting a game from
its own menu, openSU does not notice and keeps showing it as running.

## Evidence

Devoid, started from its desktop entry, `sh -c "dotnet build ... && exec Godot_v4.7.2-... --path ."`:

- 14:16:17 it starts in `opensu-22447-game-3.scope` (pid 119187); 14:18:38 Godot logs its exit and
  Gamescope's focus goes back to openSU. openSU never logs `finished`; four minutes later `/state`
  still says `inGame` and `launching`.
- The scope still holds two processes, both left by `dotnet build`: an MSBuild node
  (`/nodeReuse:true`) and Roslyn's `VBCSCompiler`, which wait for the next build. Pid 119187 is gone.

## Cause

`src/launch/handoff.cpp:Handoff::stillRunning` takes a game as running while its group holds anything
and any process on the machine matches its hint. `src/library/own_games.cpp:processHintOf` gives a
shortcut that runs `sh -c` the hint `sh`, which some process on the machine always contains, so the
build servers left in the scope kept the game running.
