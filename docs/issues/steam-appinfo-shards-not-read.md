---
id: 373
title: Steam's sharded app cache is not read, so Steam games skip fumarole
status: resolved
created: 2026-12-19
---

# Steam's sharded app cache is not read, so Steam games skip fumarole

Seen 2026-12-19 on the Ally: with Steam set to fumarole, bit Dungeon II (331440) still started through
the Steam client (`steam -applaunch`), a slow cold start, though `fumarole launch 331440` runs Steam's
install of it.

## Cause

The Ally's Steam client writes its app cache in format 42: `appcache/appinfo.vdf` is replaced by 256
shard files `appcache/appinfo/appinfo_XX.vdf` (SteamDatabase/SteamAppInfo documents the layout).
`library::steam::readAppInfo` read only `appinfo.vdf`, so `steam_compat` knew no game's platforms or
Valve mapping: `windowsBuilds` found none, and `steam::Provider` handed no Steam install to fumarole.
Compatibility tools per game were lost the same way. Fedora's Steam still writes `appinfo.vdf`.

## Fix

`readAppInfo` takes the `appcache` folder: `appinfo.vdf` when present, else the shard of each app
(`appInfoShard`, Steam's hash of the id). bit Dungeon II's record there says `windows,macos`.
`tests/library/steam_compat_test.cpp` runs every compat check on all three formats.
Proven 2026-12-19 on the Ally with 0.7.2-362: `/game/launch steam:331440` started `fumarole launch 331440` under GE-Proton11-19 (Wine up in 12 s, the window 6 s later), no `steam.sh`.
