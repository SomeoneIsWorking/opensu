# A fumarole game cannot be uninstalled: "Steam is not installed"

Status: open.

Reported by the player (2026-12-01, Mac):

> a game I installed via fumarole couldn't be uninstalled saying "Steam is not installed"

`src/app/uninstall_job.*` uninstalls every `steam:` game through `steam::Uninstaller`, which needs
Steam; a game fumarole installed (`src/library/fumarole_installs.*`) has to go through fumarole.
