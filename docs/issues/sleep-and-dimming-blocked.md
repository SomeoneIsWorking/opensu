---
id: 287
title: openSU blocks sleep and screen dimming
status: resolved
created: 2026-12-15
updated: 2026-12-15
---

# openSU blocks sleep and screen dimming

Reported 2026-12-15 (Fedora): openSU keeps the machine from sleeping and the screen from dimming.
Expected:
- Not serving games (the Ally, which should be able to go off): openSU never blocks sleep.
- Serving games ("server mode": a device other openSUs play on, see
  [game-server-toggle](../plans/game-server-toggle.md), [client-only-device](../plans/client-only-device.md)):
  it may keep the machine awake to serve, but it never blocks the screen from dimming.

Not yet traced. openSU's own code has no screensaver or sleep inhibitor, so the suspects are
SDL's default (SDL turns the screensaver off while a window is open unless
`SDL_HINT_VIDEO_ALLOW_SCREENSAVER` is set), Gamescope, and a running game's own inhibitor.
Serving today is Settings › LAN › Share games here (`lanShareGames`, `src/app/lan_settings.cpp`),
the player said 2026-12-15; it sits in the wrong place and moves to Settings › Streaming
([game-server-toggle](../plans/game-server-toggle.md)).

## Cause

`src/app/shell_window.cpp`: SDL turns the screensaver off as its first window opens (its default
for `SDL_HINT_VIDEO_ALLOW_SCREENSAVER`), so openSU held SDL's "Playing a game" inhibition on
`org.freedesktop.ScreenSaver` from start to quit. KDE takes that one inhibition as blocking both
the screen's dimming and sleep. On Fedora's desktop the same inhibition was listed for every other
SDL program running (x2native, sms, spyro_port). Nothing held the machine awake on purpose while
it hosted.

## Fix (2026-12-15)

- `ShellWindow::keepScreenOn`: the screensaver is allowed again as the window opens and is held
  only while a game plays here.
- `host::LogindSleepBlock` (`src/host/sleep_block.*`): while Host games for other devices
  (`lanShareGames`) is on and LAN runs, logind's `sleep` inhibitor is held. The screen still dims.
- The switch moved from Settings › LAN to the head of Settings › Streaming as **Host games for
  other devices**. It is still `lanShareGames`, with the same saved value and the same owner
  (`LanSettings::hostingRow`).

Shown on the Ally (opensu-os, this build), 2026-12-15:
- Hosting off and idle on Home: KDE's `ListInhibitions` is empty, and `systemd-inhibit --list` has
  only the system's delay inhibitors and PowerDevil's key handling.
- Hosting on: `openSU … sleep … hosting games for other devices … block` is listed, and KDE's list
  stays empty, so the screen still dims. The log has "[power] the machine stays awake: hosting
  games for other devices".
- On Fedora, Settings › Streaming shows the row at its head and LAN no longer has it
  (`scratch/sleep/streaming_page.py`).
