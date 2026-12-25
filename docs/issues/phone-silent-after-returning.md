---
id: 532
title: Interface sounds stay silent on the phone after openSU returns to the front
status: investigating
symptom: No interface sounds on the phone after switching to another app and back
state_items: [S077]
tags: [android, audio, sdl]
created: 2026-12-24
updated: 2026-12-24
---

# Interface sounds stay silent on the phone after openSU returns to the front

Reported on the HONOR 600 (Android 17) on 2026-12-24. The phone's media metrics show openSU's stream playing for 14 s,
paused as openSU was left, and `disconnect, state=STARTING` as it came back; no stream was opened after that.

Cause: `SDL_aaudio.c:ResumeOneDevice`. Android can take a paused stream's track away. `AAudioStream_requestStart` then
fails without the error callback that makes SDL rebuild the stream, and SDL only noted the failure in the log.

Fix: the failed start is handed to the device thread as that error, which rebuilds the stream (the SDL fork).

It was first made only in the SDL openSU uses on the PC. The Android app takes its SDL from android-port, so the phone
stayed silent until the fix went there too (SDL 40a92f0c5, the same day).

Next step (2026-12-25, before a restart of the Fedora PC): `scratch/eng/phonewait.sh` waits until 19:00 for openSU to be in
front on the phone, then runs wine-android's `scratch/phonethird.py`: the Wine download's dialog and progress (533, 534), its
notification (535) and the sound's return. It was waiting, nothing had run; start it again after the restart, output in
`scratch/eng/phone2.out`.
