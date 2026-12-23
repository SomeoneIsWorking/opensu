---
id: 212
title: A Steam launch that does not start cannot be cancelled or closed
status: open
created: 2026-12-03
updated: 2026-12-23
---

# A Steam launch that does not start cannot be cancelled or closed

Reported 2026-12-03 (Fedora desktop, the user's own openSU, pid 694304), a photo of the
launch card for Guacamelee! Super Turbo Championship Edition reading "Cancelling" with a moving
bar: it is stuck, nothing closes it, and the game had also failed to launch earlier.

## Observed

- 20:14:52 `steam -applaunch` exited 0; 20:15:23 "closed before it showed a window".
- 20:15:26 launched again; 20:15:30 Cancel; then "closing ... from a menu" nine times until
  20:16:30, when openSU was closed and waited; 20:18:31 "Steam did not let go of Guacamelee!
  ... within 180s", force-closed.
- Steam's DevTools listed no pages that run (19:42:21), as in
  [steam-update-devtools-no-pages](steam-update-devtools-no-pages.md).

## Expected

The game starts. A launch that does not start can be cancelled at once, and the card closes.

## Cause

- The stuck cancel: `src/launch/handoff.cpp:Handoff::endSteamLaunch` waited until Steam's launch
  record showed the launch taken and dropped. The record is read through Steam's DevTools, which
  this PC cannot reach (qBittorrent holds 8080, [steam-update-devtools-no-pages](
  steam-update-devtools-no-pages.md)), so no record ever came and the card waited the full 180 s.
  Fixed: `SteamAppActivity::unread` says the record cannot be read, and a cancel then ends once
  no process of the game is left. Shown 2026-12-04 on fedora: Guacamelee launched, closed 4 s in,
  over 0.8 s later.
- The launch that does not start: Steam's log shows the launch "waiting for user response to
  ShowInterstitials", a dialog in Steam's own window, which openSU hides in its Gamescope
  and does not handle; without DevTools it cannot even see the task. Before that, "Standalone
  evaluator returned error code for app 275390" (its install script).

2026-12-23: ShowInterstitials and Steam's other notices are now passed on by `src/steam/launch_activity.cpp`'s
recorder as they come, and a request that wants an answer is asked in openSU over the launch card
([steam-launch-waits-on-hidden-eula](steam-launch-waits-on-hidden-eula.md)). Before, the recorder read the
wrong argument of Steam's callback and saw no request at all. Fedora and the Ally play through fumarole since,
which shows no such dialog.

Left to show: with Steam set to the client in Managed mode and port 8080 free, Play Guacamelee (275390); it
starts with no dialog left waiting.
