---
id: 96
title: The game sees the screen it is played on
status: done
created: 2026-11-26
updated: 2026-12-25
---

# The game sees the screen it is played on

A running game's display is always the screen the player is on now: this computer's monitor when
played here, the guest's screen when streamed. One owner decides which screen that is; the launch
arguments of the nested Gamescope, its live mode and the stream's encode size all read it.

- At launch: a game started for a guest starts at the guest's screen size, one started here at the
  monitor's.
- While it runs, the size and refresh follow every change: the local monitor's mode (docking, a
  mode change, another output), a guest's screen (rotation, docking, a desktop guest's window), a
  guest taking over or joining, and the player moving back here. The nested Gamescope takes the
  new mode live through our fork, so the game sees a resolution change rather than a scaled
  picture.
- The stream may be encoded below the guest's size when the measured link or encoder needs it; the
  guest upscales it (FSR 1).

## Built

- A guest's ask to play carries the pixels its window shows the picture in (`PlayRequest`
  `screen`). A game started for that guest launches at that size (`LaunchRequest::screen`).
- `RemotePlay::playerScreen` names the guest in the player's seat: the one a game was started for,
  or one that took over the player's own seat. Its screen is the size it last reported (`Report`),
  or failing that the screen it asked from.
- `GamePresentation::showOn` follows that screen every frame. The running game is resized when it
  changes or when the player comes back here. For a guest screen larger than this one the stage's
  output grows to hold it, up to 7680 pixels a side, and is this screen's again once the player is back.
- This computer's own screen changing while a game runs reaches the stage, not the game
  ([490](../issues/stage-keeps-its-first-size.md) says why).
- The picture is coded smaller than the guest's screen when its link or encoder needs it
  (`stream/guest_fit`), and the guest upscales it.

## Asked

2026-11-26:

Remote play stutters. A game should be launched at the guest's resolution, or be told when the
resolution changes, and the same applies locally: a change of screen is detected the same way for a
remote or a local screen, and the game always sees the screen being played on, the guest's or the
host's.

## Proof

A local monitor change, a launch for a guest, a switch between here and a guest, and a guest's
screen change, each while a game runs, with the size the game reports following; and the remote
stutter's before and after numbers on the Ally.

Shown 2026-12-25 with two paired openSUs in hidden runs, the host's screen 3840 x 2160: a guest upright at 1440 x 3200
has the game started at that size with the stage's output grown to 3840 x 3200, the stream runs at 59 pictures a second,
and after Continue here both are 3840 x 2160 again. The local change is shown in 490; the guest's own turn is covered by
`game_presentation`.
