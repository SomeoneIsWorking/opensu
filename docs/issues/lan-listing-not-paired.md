# A paired openSU's library is refused as not paired

Status: open.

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
