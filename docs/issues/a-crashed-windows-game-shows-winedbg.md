---
id: 540
title: A Windows game that crashes shows Wine's debugger window
status: resolved
symptom: After a crash the player sees Wine's own crash dialog with a backtrace, and the game counts as running until it is closed
state_items: []
tags: [wine, android, launch]
created: 2026-12-25
updated: 2026-12-25
---

Seen with LIMBO on the tablet (539). Wine's `winedbg --auto` opens a dialog unless
`HKCU\Software\Wine\WineDbg\ShowCrashDialog` is 0, which Proton's prefixes set. The same line goes into `wine.inf` of the
Wine forks: Wine for Android has it from 11.22-3, and wine-opensu has had it from GE-Proton's own patches. The backtrace stays in the game's log, and the game
ends, so openSU can say it did.

11.22-3 is published (2026-12-25); a real crash under it has not been seen.

Seen 2026-12-25 on Fedora with wine-opensu 11-19-2, in a new prefix: a program that reads address 0 three seconds after its
window came ends by itself with status 5 and no dialog, and the prefix holds `ShowCrashDialog` 0.
