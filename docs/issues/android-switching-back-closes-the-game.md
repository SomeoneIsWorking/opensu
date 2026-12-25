---
id: 547
title: Coming back to a Windows game on the phone closes it and crashes openSU
status: resolved
symptom: after a look at another app, opening openSU again ends the game and leaves the phone's home screen, turned sideways
state_items: []
tags: [android, wine]
created: 2026-12-25
updated: 2026-12-25
---

Reported on the phone (HONOR 600, openSU 0.7.2-866) on 2026-12-25 with a picture of the home screen turned sideways.

Android's records of that run: the shell came to the front and sent the game forward, then stood in front again half a second
later and was told to quit, which closes every game (`GameLaunch::closeAll`). The shell crashed 4 s later in
`vkDestroySurfaceKHR`; a run at 12:33 the same day ended in `pthread_mutex_lock` on a destroyed mutex.

Crash: `SDLActivity.onDestroy` waits one second for SDL's thread and then frees SDL under it. Closing the game took 3 s.
`ShellActivity` now waits for the shell to end, then ends the process, as SDL cannot start twice in one.

Quit: the order of events is that of Android making the shell's Activity anew for a change its manifest does not name (the
list lacked the colour mode, font, locale and others), which the phone's screen going from upright to sideways can bring.
Not proven: the phone keeps no log of it. Every such change is named now, a Back that no view takes no longer closes the
Activity, and the shell's log says why Android ended it.

Seen on the MatePad on 2026-12-25 (0.7.2-898): Home and back through the launcher left Zuma's Revenge and openSU running.

Seen on the phone on 2026-12-25 (0.7.2-935): Home for 8 s and back left the game, its Wine and openSU running in the same processes.
Plan 556 did away with the task moves behind this: the game is in the shell's own window. Seen on the phone on 2026-12-26: Home
and back six times.
