---
id: 213
title: A Game Server switch in place of the per-device "control games here" permission
status: done
created: 2026-12-03
updated: 2026-12-23
---

# A Game Server switch in place of the per-device "control games here" permission

Asked 2026-12-03 (device not stated): in place of a permission to launch games remotely from here, a
Game Server switch that does the same and also decides things such as the tray icon's behaviour.

## To build

- One Game Server switch for the device, in place of each paired device's "Lets <name> control
  games here": on, paired devices may start, continue and close games here; off, they cannot.
- The same switch decides the tray icon's behaviour (a device that serves games keeps running in
  the tray when its window closes).
- Relation to Share games here ([client-only-device](client-only-device.md)): to decide whether it
  joins this switch or stays apart, and report.

## Where it lives

The player, 2026-12-15 (Fedora): the switch already exists in effect as Settings › LAN › Share
games here (`lanShareGames`), but in the wrong place. The settings about streaming from this device
move into Settings › Streaming. Its wording may lean towards a server, but not the bare name
"Server mode": that reads as hosting only, and a device with the switch on still plays other
devices' games.

## Status

In progress. Built 2026-12-15: the switch is Settings › Streaming › Host games for other devices
(`lanShareGames`, `LanSettings::hostingRow`), moved from Settings › LAN with its saved value. While
it is on, logind's sleep inhibitor keeps the machine awake for the other devices, and the screen
still dims ([sleep-and-dimming-blocked](../issues/sleep-and-dimming-blocked.md)).

## Built (2026-12-23)

The per-device permission is gone (`Peer::control`, `Listing::control`, `Game::hostControl`): while
Host games for other devices is on, a paired device starts, continues, closes and installs games
here; off, nothing is listed and nothing can be asked for. Copying from here keeps its own switch
per device. Closing the window keeps openSU in the tray only while it hosts, and ends it otherwise.

Shown: `tests/lan/lan_node_test.cpp` (closing, installing, a game not listed),
`tests/app/now_playing_controller_test.cpp`.
