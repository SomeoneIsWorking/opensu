---
id: 131
title: fumarole's games vanish after updating Painted Wall
status: resolved
created: 2026-12-01
updated: 2026-12-01
---

# fumarole's games vanish after updating Painted Wall

Found 2026-12-01 on the Mac by mac-rc: after updating to 0.6.0-688-g2a13c77f the library lost every
fumarole game. settings.json had `integrations.steam=false`, as on 2026-11-28 when the older
build still listed Dust ("fumarole: Dust is installed", 522 games). Since 9ce29ccd fumarole is
the Steam integration (`.fumarole = steam`), so an existing setup with Steam off loses its
fumarole games until Steam is added again. Wanted: an existing setup whose fumarole has installs or
an account keeps them, as Steam through fumarole (`steamKind` fumarole).
mac-rc set `integrations.steam=true`, `steamKind=fumarole` by hand to go on testing (backup
`settings.json.bak-2026-12-01`).

Fixed 2026-12-01: `IntegrationsInForce` takes Steam through fumarole at start when the settings have Steam off and no `steamKind` and fumarole has installs or an account (`fumarole auth --status`), and saves it.
