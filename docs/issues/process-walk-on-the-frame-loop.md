---
id: 521
title: Finding a game's processes reads the whole process table many times over
status: investigating
symptom: about once a second one pass of openSU's loop costs a hundred times a usual one while a game is hosted for a stream or runs hidden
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
