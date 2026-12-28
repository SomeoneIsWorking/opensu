---
id: 591
title: A game just installed can be installed again, and Play then fails with status 1
status: investigating
symptom: '"Resident Evil 5 did not start (its program ended with status 1)" right after its install finished'
state_items: []
tags: [install, launch, macos, fumarole]
created: 2026-12-28
updated: 2026-12-28
---

# A game just installed can be installed again, and Play then fails with status 1

Reported 2026-12-28 on the Mac (M2 MacBook Air) with a picture of the message, for Resident Evil 5 (Steam 21690,
through fumarole, copied from fedora).

From `opensu.log`: the install finished at 18:04:19.5, and the library listed the game as installed at 18:04:21.8. At
18:04:21.2, in between, a second install of the same game began. fumarole marks a game unfinished while it installs, so
three presses of Play (18:04:24, 18:04:28, 18:05:13) ended with status 1, its reason ("app 21690 did not finish
installing") only in the game's own log. The second install ended at 18:05:14 and the next Play started the game.

Cause: `src/app/installs.cpp:Installs::request` knows only the jobs that run or wait. Once a job ends and until the
library is read again, the game is neither under way nor installed, so the page's button still installs. `ShellApp::launch`
does not ask whether a job is at work on the game either.
