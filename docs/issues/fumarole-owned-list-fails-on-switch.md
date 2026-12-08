---
id: 215
title: Switching Steam to fumarole dropped every Steam game until a restart
status: open
created: 2026-12-04
updated: 2026-12-04
---

# Switching Steam to fumarole dropped every Steam game until a restart

Found 2026-12-04 (Fedora desktop, my own Painted Wall unit) while doing the user's "You can switch
fedora to fumarole too" (2026-12-03).

## Observed

After `POST /settings` set `steamKind` to `fumarole`, three catalog loads at 21:03:22, :23 and :33
each logged "Steam: fumarole could not list the account's games; is it signed in?" and loaded 770
games, none from Steam. After a restart the catalog loaded 1138 games. `fumarole list --json` run
by hand at 21:09 exited 0 with 28 KB of JSON.

## Cause

Unknown. `src/library/fumarole_installs.cpp:Installs::owned` discards fumarole's stderr and status,
so the log does not say why `list` failed; and `src/library/steam.cpp:Provider::list` lets the throw
fail the whole Steam source, installed games included.

## Expected

The switch lists the account's games. A failed owned list says why, and Steam's installed games
stay listed.

## Reproduction attempts

2026-12-04 on fedora, switching `steamKind` to `client` and back to `fumarole` through
`POST /settings`: once after 25 s, once after 150 s with Isolated Steam running. Both listed the
account's games (810, then 1138), and six hand runs of `fumarole list --json` during the switch
exited 0. Not reproduced; the next step is getting fumarole's stderr into the warning so a
recurrence says why.
