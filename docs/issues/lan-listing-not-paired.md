---
id: 133
title: A paired openSU's library is refused as not paired
status: resolved
created: 2026-12-01
updated: 2026-12-25
---

# A paired openSU's library is refused as not paired

Status: fixed.

Found 2026-12-01 on the Mac by mac-rc: since the Mac's build 0.6.0-688-g2a13c77f, every listing of
fedora's library answers "it is not paired with this openSU". The Mac's `lan.json` is unchanged
since 2026-11-17.

## What fedora's log shows

At the time no openSU of the player's ran on fedora; the only ones were `tools.game_run`'s hidden
runs (11:36-11:37Z). They use the player's own home, so they announce on the LAN as fedora. They
refused the Mac's `GET /lan/library` ("refused ... from an openSU not paired with this one", with no
"secret ... cannot be read" warning, so the keyring answered without the peer's secret) and Air
and bazzite refused them back. Why their peer secrets were missing is not traced yet. Still to do:
recheck from the Mac against fedora's own openSU, and keep a hidden run on the player's home from
joining the LAN as that machine.

## Retest

2026-12-01 12:17Z, with fedora's own openSU running (e28890cf): the Mac gets "fedora lists 157
games" 1.3 s after start, no refusals, `/state` lanSeen 2, lanPaired 1. Pairing was never broken;
the Mac had reached a hidden `tools.game_run` run answering as fedora. Left: a hidden run on the
player's home joins the LAN under the player's name and refuses its peers.

Since 2026-12-15 one openSU per profile joins the LAN
([second-opensu-takes-the-lan-name](second-opensu-takes-the-lan-name.md), 4f473f035), so a hidden run
stays off it while the player's own openSU runs. With none running, as here, a hidden run on the
player's home still joins under the player's name.

## Hidden runs (2026-12-23)

What was left is fixed: a hidden run works on copies of the player's files and never reads the
keyring, so on the player's own home it had the paired openSUs without their secrets, announced
itself under the player's name and refused them. `LanService::start` now keeps such a run off the
LAN (`PeerBook::provesItself`); one that has the secrets, as the two-machine tests do, joins as
before.

Seen 2026-12-25 on Fedora (0.7.2-856): a hidden run on a home of its own with LAN on and a made-up pairing, so no other
openSU held its profile, logs "this hidden run stays off the LAN: it has the player's paired openSUs but not their
secrets" and never starts the LAN node.
