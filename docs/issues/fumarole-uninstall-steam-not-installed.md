---
id: 124
title: A fumarole game cannot be uninstalled: "Steam is not installed"
status: resolved
created: 2026-12-01
updated: 2026-12-22
---

# A fumarole game cannot be uninstalled: "Steam is not installed"

Status: resolved (df9831f62, fumarole a5a1709). It was not checked on the Mac, where work is
abandoned (docs/project-goals.md).

Reported by the player (2026-12-01, Mac):

a game installed through fumarole could not be uninstalled; it said "Steam is not installed".

`src/app/uninstall_job.*` uninstalls every `steam:` game through `steam::Uninstaller`, which needs
Steam; a game fumarole installed (`src/library/fumarole_installs.*`) has to go through fumarole.

The game was Dust: An Elysian Tail, fumarole's only install on the Mac; the attempt logged
nothing in `opensu.log` or fumarole's logs (read 2026-12-01 through `mac-rc`). fumarole had no
`uninstall` command.

Fixed: fumarole gained `fumarole uninstall <appid>` (fumarole a5a1709), and `UninstallJob` sends
a game with `fromFumarole` to it instead of Steam. Shown in a hidden run on a scratch copy of
Zuma Deluxe's fumarole install: the confirm reads "fumarole deletes the copy it installed", the
toast "Zuma Deluxe uninstalled", and the copy and its record are gone.
