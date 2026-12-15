---
id: 296
title: openSU should cost nothing while idle with the screen off or dimmed
status: resolved
created: 2026-12-15
updated: 2026-12-15
---

# openSU should cost nothing while idle with the screen off or dimmed

The player, 2026-12-15 (Fedora), after openSU stopped blocking sleep and dimming
([sleep-and-dimming-blocked](sleep-and-dimming-blocked.md)): when openSU is idle and the screen is
off or dimmed, it should spend nothing on rendering: no frames drawn, no GPU work, its loop asleep
until input, a game or a LAN request wakes it.

Related: [shell-loop-costs-at-rest](shell-loop-costs-at-rest.md),
[idle-shell-main-thread-cost](idle-shell-main-thread-cost.md),
[draw-on-change](../plans/draw-on-change.md).

## Measured before (2026-12-15, Fedora)

The installed openSU on Home, nothing touched, the TV (3840x2160) already off by KDE's own
timeout; `perf stat -e instructions:u --per-thread` over 10 s and the GPU's busy time from the DRM
fdinfo, after 30 s:

| | main thread | SDL audio thread | GPU gfx busy | passes |
| --- | --- | --- | --- | --- |
| screen off | 45.3 M insn/s | 7.6 M insn/s | 37 ms/s | about 17 a second, all drawn |
| screen on (hidden run at 3840x2160, the cost a shown shell has) | 112 M insn/s | | 401 ms/s | about 55 a second, all drawn |

openSU did not know the screen was off or dimmed: SDL gives no sign of it (no occlusion event under
KWin with the output off; a test window kept presenting at about 1700 frames a second with vsync
on), so a dimmed screen cost the same as a bright one.

## Cause

`app/shell_app.cpp`'s loop drew and presented every pass whatever the desktop's state, and no
owner learned that the player was away. Two owners also spent while nothing happened: the UI
sounds' audio device kept SDL's thread mixing silence (`audio/sdl_sound_player`), and
`GiveawaysController::service` rebuilt the offer list each second, matching each offer against the
whole library (2.2 M instructions a pass once the drawing stopped).

## Fixed

- The desktop's idle state reaches openSU (`host::DesktopIdle`, `session::WaylandDesktopIdle`):
  KWin's ext-idle-notify-v1 idle notification after five minutes without input
  (`host::dimsAfter`, the default dim delay of Plasma and GNOME), inhibitors counted. KWin tells a
  client neither the dim nor the DPMS state (DPMS is only in KDE's own `org_kde_kwin_dpms`
  protocol), so the desktop's idle, which drives both, stands for them.
- `app/loop_rest` rests the loop when the desktop holds the player away, openSU had no input of its
  own for as long (pads, which the desktop does not see), and no game, remote play or launch runs.
  A resting pass draws nothing unless the clock's minute turned (so a dimmed screen keeps the right
  time) or a probe waits for a frame, then sleeps up to a second, looking for events every 100 ms
  (SDL's own wait polls every millisecond while a pad is open). The control bridge and the LAN
  listener wake it at once.
- The UI sounds' device is closed while resting with nothing else on it and opened again on wake.
- The offer list is built again only when the board, the library or the stores turned on changed,
  or an offer started or ended (`giveaways::nextChange`), and the library's games are indexed once
  per build.
- Pad presses reach the desktop's idle timer (`host::DesktopActivity`, called from the loop with
  `input::LastDevice::padInputs`): KWin does not watch pads (its game controller plugin is off by
  default), so a pad player on Home had the screen dimmed and turned off under them. openSU sends
  `org.freedesktop.ScreenSaver.SimulateUserActivity` on the session bus, at most every 20 s while
  pads are pressed, without waiting for an answer; in Plasma KWin serves it and starts every idle
  timer over. Hidden runs never send it.

## Shown (2026-12-15, Fedora, the TV off)

The installed build, Home untouched: `[idle] the desktop is idle` and `[loop] resting` 5 minutes
after start, then `[audio] the audio device is closed while openSU rests`. Over the resting stretch
(`[perf] shell loop at rest`): 70 passes in 67 s, 2 drawn (the two frames probes asked for),
p50 0.37 M user instructions a pass. Over 10 s at rest: the main thread 8.4 M user instructions a
second (`perf stat -t`; one 10 ms tick of CPU), most of it SDL's event pump each 100 ms; GPU gfx
busy 0 ms/s; the SDL audio thread gone. From 53 M a second and 37 ms/s of GPU with the screen off. A resting
`POST /tab` answered in 32 ms and `GET /frame.png` drew Home with the clock at the right minute;
`POST /input right` woke it (`[loop] awake`, the audio device open again) and the next frame showed
the focus moved one tile.

## Shown: pads keep the screen on (2026-12-15, the Ally, Plasma desktop, docked to a TV)

PowerDevil set to turn the screen off after 60 s idle (restored after), screen state read from
KWin (`kscreen-doctor --dpms show`) every 5 s, pad presses through openSU's `/input` every 10 s:

- openSU with this change, pads pressed for 400 s: the screen stayed on throughout.
- The same openSU, nothing pressed: the screen went off at 60 s.
- A hidden openSU (which never tells the desktop), pads pressed: the screen went off at 61 s with
  presses still coming, as before the change.

The TV takes no brightness over DDC/CI, so PowerDevil has no dimming to show there; dimming and
turning off run on the same KWin idle timer.

After the runs the TV went to standby and dropped off the Ally's outputs; it comes back when the TV
is turned on.

A first press long after start was refused: the bus connection's handshake was left to the first
call, and sd-bus closes a handshake left unfinished past its timeout. On the Ally a press 11 minutes
after start logged `cannot tell the desktop the player is there: Transport endpoint is not
connected`. `host::makeScreenSaverActivity` now finishes the handshake when it opens the bus. Shown
on the Ally (18:22Z): a pad press 4 minutes after start, no warning, and `dbus-monitor` saw the
`SimulateUserActivity` call to `org.freedesktop.ScreenSaver`.

## Left

- The Ally (session mode under Gamescope, which offers no idle notifier) does not rest; its own
  session needs the same signal. Not yet shown on the Ally.
- The resting loop still looks for events every 100 ms (about 8 M user instructions a second on
  Fedora). Blocking instead is not cheap: SDL's own wait polls every millisecond while a pad is
  open, and SDL does not hand out the descriptors (the pads' evdev and hidraw nodes, udev's
  monitor) a `poll` would need, so a block would mean reading the pads outside SDL.
