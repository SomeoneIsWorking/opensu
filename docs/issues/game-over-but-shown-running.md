---
id: 574
title: A game closed by its own quit stays shown as running
status: resolved
created: 2026-12-26
updated: 2026-12-26
---

# A game closed by its own quit stays shown as running

Status: fixed (2026-12-26).

Reported by the player (2026-12-26, Fedora desktop, 0.7.2-974-g027c7b17d): after quitting a game from
its own menu, openSU does not notice and keeps showing it as running.

## Evidence

A Godot game, started from its desktop entry, `sh -c "dotnet build ... && exec Godot_v4.7.2-... --path ."`:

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

## Fix

- `Handoff::Run::handedOn`: once the started process is gone, the game is on only while a process of
  its own group carries the hint or owns a window. What else stays there is stopped with the scope. A
  Wine game in a shared prefix is still looked for on the whole machine, as the prefix's session may
  start its programs.
- `processHintOf` names the program a shell's line ends in (`Godot_v4.7.2-...`), so the game is also
  found while it runs.

## Proof

- `handoff_test`, `testWhatAGameLeavesBehindDoesNotHoldIt`: a `sh -c` entry leaves a server in its
  group and execs a game that quits by itself, with the hint on a process elsewhere. On the old code
  `start()` does not return within 20 s; with the fix it returns, and the server is ended.
- `testAWindowInTheGroupHoldsTheGame`: a launcher that ends while its game has a window is waited for.
- `own_games_test`: the hint of a shell line, with variables, a background game and a Flatpak.
- On the stuck 0.7.2-974, ending the two build servers alone made openSU log that the game had finished
  within two seconds.
- On the installed 0.7.2-998: the same game launched by openSU, its Godot process ended by a signal, an
  MSBuild server still in the scope: the finish logged in the same second.
