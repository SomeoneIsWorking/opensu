# A paired openSU's library is refused as not paired

Status: open.

Found 2026-12-01 on the Mac by mac-rc: since the Mac's build 0.6.0-688-g2a13c77f, every listing of
fedora's library answers "it is not paired with this openSU". The Mac's `lan.json` is unchanged
since 2026-11-17.

## What fedora's log shows

At the time no openSU of the player's ran on fedora; the only ones were `tools.game_run`'s hidden
runs (11:36-11:37Z). They use the player's own home, so they announce on the LAN as fedora, but a
hidden run keeps secrets in files only and never reads the keyring, so every peer's secret is
missing there: they refused the Mac's `GET /lan/library` ("refused ... from an openSU not paired
with this one") and Air and bazzite refused them back. So the Mac likely reached a hidden run, not
fedora's openSU. Two things follow: recheck from the Mac against fedora's own openSU, and a hidden
run on the player's home must not join the LAN as that machine.
