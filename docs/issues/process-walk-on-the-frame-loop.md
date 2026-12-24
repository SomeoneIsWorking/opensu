---
id: 521
title: Finding a game's processes reads the whole process table many times over
status: resolved
symptom: about once a second, with any game running, one pass of openSU's loop costs a hundred times a usual one
state_items: []
tags: [performance, launch, remote-play, battery]
created: 2026-12-24
updated: 2026-12-24
---

# Finding a game's processes reads the whole process table many times over

Found 2026-12-24 (Fedora) in the trailer's logs, looking into what is left of issue 188: `shell loop in game` p50 0.4 M and
p99 23 M instructions a pass. With vkcube as the game in a hidden run, 1700 processes on the machine: p50 0.16 M, p99
39 M, 991 M in 12 s, one burst a second.

Cause: `launch/process_tree.cpp:treesMatching` walks `/proc` once for the hint and then once more for each process that
matches it (`descendants`), and `matching` opens `root/.flatpak-info` of every process whatever the hint is. The game's
sound asks once a second, on the loop (`HiddenGameSound::follow`, and `RemotePlay::tellGuests` on a stream's host), and
the watch over a running game every 0.75 s on its own thread.
A third asker ran in every game on every device: `BackgroundGames::follow` listed each running game's processes once a
second to set its sound level, also where every level is the game's own and nothing is set.

Fix: the question is turned round. A sound stream names its process, and `Handoff::Run::owns` tells from that process
alone, upwards, whether it is a game's (`ProcessTree::inTreeMatching`, `ProcessLauncher::holds`); a level is looked into
only where one is set, four times a second. What still lists processes reads each once per walk, and looks for a Flatpak only for a Flatpak's
hint.

The same run after it: p99 0.23 M instructions a pass (39 M before), 214 M in 26 s (991 M in 12 s before). A game's own
volume still reaches its stream (a script playing a sound at 50: "plays at 0.12").
