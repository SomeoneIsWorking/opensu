---
id: 600
title: The Ally streams its games to the Mac, and bug reports made there reach their game
status: in-progress
created: 2026-12-29
---

# The Ally streams its games to the Mac, and bug reports made there reach their game

Asked 2026-12-29, before everything else: play the Ally's games from the Mac and file bug reports while doing so, first
for Tomba! 2 and Toy Story 2 (psxport). The reports have to end where psxport's tools read them.

This lifts the decision of 2026-12-16 that the Ally hosts nothing: its sharing goes on for this.

1. The Ally hosts, the Mac is paired with it, and one of the two games is seen and heard on the Mac.
2. A report filed over the stream, with the port's own key or button, written on the Ally.
3. The report where psxport reads it.

State 2026-12-29: the Mac and the Ally find each other on the network, but are not paired, and the Ally's hosting is off.
Both need the player: Host games for other devices on the Ally, then Pair on the Mac and Accept on the Ally once both show
the same code. Reports are written on the Ally, where the port runs, and read from Fedora without installing anything there:
`ssh ally 'python3 - list' < ~/repo/shared/re-harness/tools/feedback_inbox.py`. Not seen yet: a game from the Ally on the
Mac, and the port's B key and typing over the stream.
