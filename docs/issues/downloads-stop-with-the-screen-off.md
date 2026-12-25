---
id: 535
title: Downloads on Android stop while the screen is off or openSU is in the background
status: investigating
symptom: Wine's download stays at the same size from the moment the phone's screen goes to sleep
state_items: [S077]
tags: [android, downloads, install]
created: 2026-12-24
updated: 2026-12-25
---

# Downloads on Android stop while the screen is off or openSU is in the background

Seen on the HONOR 600 on 2026-12-24: the phone's screen slept after 30 seconds and Wine's 273 MB download stopped at
18 MB, the same size 15 seconds later. The game queued behind it could not start either. A download should go on with
the screen off or another app in front. Asked for the same day: a lasting notification that carries the downloads and
says how far they are.

Cause: SDL stops the app's loop while another app is in front (`SDL_ANDROID_BLOCK_ON_PAUSE`), and the loop is what moves
downloads along; Android also freezes an app that has no foreground service.

Fix: the loop turns ten times a second in the background, without drawing, and while something downloads
`src/app/download_hold.*` keeps a foreground service with one notification: what downloads, how far it is, and a tap that
opens openSU. The Play build has no such service yet (`docs/caveats.md`). Not yet seen on a device.

Also there: the phone lost its network and Wine's download failed ("Could not resolve hostname") and began again from
zero. A download that has begun now waits up to five minutes for the network and goes on from what came
(`src/net/web_client.cpp:WebClient::download`).

Seen on the phone on 2026-12-25 (0.7.2-861): a download that has begun does finish with the screen off, but Zuma Deluxe,
queued behind Wine, never began and the notification stood at 72%. The loop's thread slept on one lock without a single
wake: SDL still stopped it. SDL reads `SDL_ANDROID_BLOCK_ON_PAUSE` as its first subsystem starts, which is the gamepads',
with `ShellApp`; `ShellWindow` set it later. `main` now sets it first (`ShellWindow::keepTurningInBackground`). To be
seen on the phone.

On the MatePad on 2026-12-25 (0.7.2-883) Wine's download went from 22% to its end with the screen off. Six seconds after the
last byte EMUI froze openSU and the `tar` that unpacks (`PG_ash: F_Z`), in spite of the foreground service and the wake
lock, and both went on only when the screen came on. What downloads is left alone, so a game behind Wine now begins as
soon as Wine is all here and is unpacked beside it (`Installs::Wine::arrived`). A last download that EMUI freezes while
it is unpacked still finishes when the tablet wakes.

Tried on the MatePad on 2026-12-25 (0.7.2-925): with the screen off Wine went from 13% to about 96% in five minutes. Then someone
woke the tablet, so Baba Is You, which was queued behind it, began and finished with the screen on. Left: that same start with
the screen off.

On the phone on 2026-12-25 (0.7.2-935), screen on: Baba Is You's download began 6 s before Wine was unpacked, so the queue does not
wait for the unpacking. The start with the screen off is still to be seen.
