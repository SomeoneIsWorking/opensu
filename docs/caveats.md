# Caveats

Known limits of what ships, pending reinvestigation (`project-state`).

## A pad with motion is a DualShock 4 for every game

2026-12-20: a pad with motion (the Ally's, as a remote guest) is played as a virtual DualShock 4 so
gyro reaches the game. A game that detects Sony pads natively shows PlayStation prompts for an
Xbox-layout pad even when it never reads gyro. Lifted by a DualShock 4 only for games that use
gyro and an Xbox pad otherwise, once openSU can tell which games read motion.

## A shared Wine session keeps the first game's pad environment

2026-12-20: Wine's device service starts with the prefix's shared session, so it reads the pads
with the environment of the first game that joined it. A second game joining a live session gets
those pad settings, not its own. Recheck if pad settings ever differ per game; lifted when the
session restarts its device service for a game whose pad environment differs.

## On Android any app can use openSU's control channel

2026-12-23: the channel asks for a token on desktops only (issue 435). On Android its file would sit in openSU's
private storage, which the tools that test the release build over adb cannot read. Lifted by keeping the token where
adb's shell can read it and other apps cannot, or by switching the channel off in builds from the store.

## openSU from Google Play stops downloading in the background

2026-12-24: the service that keeps a download going with the screen off (issue 535) is in the directly installed app
only. Google Play asks for a declaration of that service, with a video, before it takes a build that has one. Lifted by
filling that in and moving the service to both builds.
