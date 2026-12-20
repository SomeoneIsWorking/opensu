# Caveats

Known limits of what ships, pending reinvestigation (`project-state`).

## A pad with motion is a DualShock 4 for every game

2026-12-20: a pad with motion (the Ally's, as a remote guest) is played as a virtual DualShock 4 so
gyro reaches the game. A game that detects Sony pads natively shows PlayStation prompts for an
Xbox-layout pad even when it never reads gyro. Lifted by a DualShock 4 only for games that use
gyro and an Xbox pad otherwise, once openSU can tell which games read motion.
