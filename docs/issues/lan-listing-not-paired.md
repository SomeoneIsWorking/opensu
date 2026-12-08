---
id: 133
title: A paired Painted Wall's library is refused as not paired
status: open
created: 2026-12-01
updated: 2026-12-01
---

# A paired Painted Wall's library is refused as not paired

Status: open (the pairing works; hidden runs still join the LAN as the player's machine).

Found 2026-12-01 on the Mac by mac-rc: since the Mac's build 0.6.0-688-g2a13c77f, every listing of
fedora's library answers "it is not paired with this Painted Wall". The Mac's `lan.json` is unchanged
since 2026-11-17.

## What fedora's log shows

At the time no Painted Wall of the player's ran on fedora; the only ones were `tools.game_run`'s hidden
runs (11:36-11:37Z). They use the player's own home, so they announce on the LAN as fedora. They
refused the Mac's `GET /lan/library` ("refused ... from a Painted Wall not paired with this one", with no
"secret ... cannot be read" warning, so the keyring answered without the peer's secret) and Air
and bazzite refused them back. Why their peer secrets were missing is not traced yet. Still to do:
recheck from the Mac against fedora's own Painted Wall, and keep a hidden run on the player's home from
joining the LAN as that machine.

## Retest

2026-12-01 12:17Z, with fedora's own Painted Wall running (e28890cf): the Mac gets "fedora lists 157
games" 1.3 s after start, no refusals, `/state` lanSeen 2, lanPaired 1. Pairing was never broken;
the Mac had reached a hidden `tools.game_run` run answering as fedora. Left: a hidden run on the
player's home joins the LAN under the player's name and refuses its peers.
