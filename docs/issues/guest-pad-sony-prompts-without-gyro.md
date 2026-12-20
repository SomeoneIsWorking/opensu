---
id: 378
title: A guest or held pad with motion becomes a DualShock 4 even for games that never use gyro
status: open
created: 2026-12-20
---

# A guest or held pad with motion becomes a DualShock 4 even for games that never use gyro

Raised 2026-12-20 while fixing 377: a pad with motion (the Ally's) is played as a virtual
DualShock 4 so gyro reaches the game. A game that detects Sony pads natively then shows PlayStation
prompts, wrong for an Xbox-layout pad, even when it never reads gyro.

## Wanted

The virtual pad is a DualShock 4 only for a game that uses gyro, and an Xbox pad otherwise.
