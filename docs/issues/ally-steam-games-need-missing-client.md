---
id: 358
title: Steam games on the Ally fail because the Steam client is not installed
status: open
created: 2026-12-19
updated: 2026-12-29
---

# Steam games on the Ally fail because the Steam client is not installed

Reported by the player (2026-12-19, Ally): a Steam game started with Steam set to fumarole
failed, and still failed after switching to Isolated Steam. Ys X - Nordics would not start
either, because it went through Lutris; it should run on openSU's own Lutris handling instead.
Wanted: fumarole works with no Steam installed (or fetches the Steam files a game needs), and
the Steam integration installs Steam when it is missing and can be installed.

Observed (Ally log, 10:00–10:03 UTC):
- bit Dungeon II and Shovel Knight: Treasure Trove, under fumarole, Managed and Isolated alike:
  `Steam is needed; starting it in its mode`, `steam is not on PATH`, `Steam did not start`.
- Ys X - Nordics: `could not start lutris`. Neither `steam` nor `lutris` is installed.
- Ys X's Lutris config names Wine `GE-Proton10-34` (from `runners/wine.yml`), and
  `lutris_games.cpp:readStart` only takes a game Lutris runs on `ge-proton`, so the game is
  handed to the `lutris` program.

The player (2026-12-19, Ally) also wants fumarole to run a game's Linux build, not only its
Windows one, and did not know Steam was gone: the Ally was rebased from Bazzite to Fedora
Kinoite 45, which dropped Bazzite's `steam` package; `~/.local/share/Steam` (with `steam.sh`)
and its `steamapps` stayed.

Work:
- `steam/client.cpp:startOwn` finds only `steam` on PATH: start the user's own Steam install
  (`steam.sh` in its root) when there is no `steam`, and fetch Steam's bootstrap when there is
  neither.
- fumarole has no native `steamclient.so` (its project-state row is "missing"), so openSU sends
  Linux builds to the Steam client (`store_builds.hpp:fumaroleOwnOs` is empty on Linux).
- Ys X: start it on openSU's own Wine as Lutris would, not through the `lutris` program (built 2026-12-29 for every
  Lutris game, plan 621).

Steam start (2026-12-19): `steam::Client::program` is the one lookup of the client's launcher,
`steam` on PATH, else `steam.sh` in the discovered Steam install; Managed and Isolated start it,
and `steam -applaunch` goes through it (`SteamGate::program`). Ys X's Lutris config on the Ally
was set to Lutris's `ge-proton` target (its original kept beside openSU's data), so openSU runs it
itself.

2026-12-19, Ally: the first build of this fix (77dbee0eb) crashed with `std::bad_alloc` 4 s after
start: `Client::program` looped over `roots()` of a temporary `Library`, gone before the loop read
it. The session then fell back to Plasma. Fixed in 67aaafbd3 (the `Library` kept in a local;
`steam_client` test starts Steam through an install's `steam.sh`). The Ally's `current` is back on
0.7.2-302 and `next` names 0.7.2-342, which openSU takes at its next start; not yet run there.

Steam launches (2026-12-19, Ally): with Steam started, bit Dungeon II still closed within a second
of `-applaunch`. Run step by step inside Steam's sandbox, the runtime and Proton start the game,
but Steam's `steamrt64/reaper`, which every Steam launch goes through, is a 32-bit program needing
`/lib/ld-linux.so.2`, and the Ally's openSU OS image has no 32-bit glibc (Bazzite had it). Every
Steam game fails there in any mode. A Secret Service proxy change (letting the launcher service own
its base bus name) was made on a flawed test, which lacked `SRT_LAUNCHER_SERVICE_ALONGSIDE_STEAM`,
and was reverted. Proper fix: Steam's 32-bit system needs on the OS (opensu-os image), or a Steam
that brings its own (the Flatpak); opensu-os lists shipping Steam itself as a non-goal.

The player (2026-12-19): a broken prefix must be repaired on its own. bit Dungeon II's compatdata
held only an empty `pfx/drive_c` with no `version`; Proton set it up itself on its first real run
("Upgrading prefix from None to 11.0-100"), and openSU's own Wine launches run `wineboot` (Wine)
or Proton's launcher (umu-run), which do the same.

2026-12-23: with no Steam client openSU now starts every Steam install through fumarole, Linux builds as well
(`library/steam.cpp`, `fumarole_installs.cpp`; checked by the `steam` test). Before, a Linux build was sent to
the client that is not there. Known limit, in fumarole: a Linux build made for the Steam Runtime can fail
outside it. Waiting on one thing: a Steam game with a Linux build started on the Ally, with no client running.
