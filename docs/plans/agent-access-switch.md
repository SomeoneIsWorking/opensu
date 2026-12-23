---
id: 487
title: A switch that allows or disallows agents on this device
status: in-progress
created: 2026-12-23
updated: 2026-12-23
---

# Agent access

Asked by the player (2026-12-23, ROG Ally): a switch inside openSU that says whether agents may use the device. It
came while test runs from other machines were starting games on the Ally that the player was using.

## Design

- One row, "Agent access", in Settings and in the quick menu, so it can be changed without leaving a game. It is on
  until the player turns it off, and stays as it was set over a restart.
- Off, agents have neither way in:
  1. openSU's control channel refuses every request, with a reason an agent can read. The answer says nothing of
     what is being played.
  2. The device takes no remote logins (SSH), and those that are open end, with what they were running. This needs
     root, so it is a command of openSU's root helper; where the helper is missing or older, the row offers the root
     step first and says that remote logins still work until then.
- Turning it on again gives back what was there: a machine whose remote login was off before stays that way.
- Only the player at the device can turn it on. No probe, setting request or paired device can.
- Remote play, sharing and pairing with the player's other devices go on: they are the player's, not agents'.
- The row says plainly that off also stops the player's own remote logins.

## Phases

1. The setting, the row and the control channel's refusal.
2. Remote logins through the root helper.
3. The quick menu's row.
4. `tools/deploy/restart_if_idle.sh` and the other tools say "agents are not allowed here" and stop.

## State

- 2026-12-23: all four phases are built: Settings › Agent access and its row in Quick settings, the control channel's
  refusal, the root helper's `remote-logins`, and the idle-restart tool's own words for it. Shown in a hidden run: the
  row in both places, and with it off `/state` and `/input` both answered 403 with the reason. The remote logins are
  proven by a run of the helper script against stand-ins for systemd's tools only.
- Left: turning it off and on by hand on the Ally, once its openSU and root helper are of this version (Stop logins
  from elsewhere too, one password).
