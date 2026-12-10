---
id: 171
title: Steam games installed through fumarole do not show as installed
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# Steam games installed through fumarole do not show as installed

Reported 2026-12-03 (ROG Ally): games installed in Steam still do not show as installed when
fumarole is used.

Status: fixed 2026-12-03.

Reproduced on the Ally (Steam through fumarole): Terraria and Hades, installed by the Steam client,
read Not installed. Roboquest's own fumarole record still says `"state" "installing"` (fumarole
never finished it), so it rightly reads Not installed; Celeste, complete, read Installed.

Cause: `app/integrations_in_force.cpp:IntegrationsInForce::catalogStores` left the Steam client's
libraries out in fumarole mode, so `library/catalog.cpp:makeCatalog` gave `steam::Provider` an
empty library and the Steam client's installs were only owned games. Once read, they launched
through `steam -applaunch` because `makeCatalog` took the command line's `startSteam` as a Steam
client, and fumarole refuses a Linux install ("does not launch on this system").

Fix: with Steam added either way the catalog reads Steam's libraries; through fumarole it also
lists the owned games and there is no Steam client, so a Steam install whose Windows build Steam
runs (`steam_compat:windowsBuilds`: a picked or mapped tool, or no Linux build, also under Steam's
unnamed default) plays through fumarole, and a native one stays Steam's.

Shown on the Ally: 2284 installed instead of 2243; Terraria reads Installed, update available, and
starts through Steam (its Linux build); Hades starts through fumarole and reaches its title screen.
