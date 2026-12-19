---
id: 362
title: Steam cannot be switched between fumarole and the Steam client once added
status: open
created: 2026-12-19
updated: 2026-12-19
---

# Steam cannot be switched between fumarole and the Steam client once added

Reported by the player (2026-12-19, Ally): there should be a way to switch Steam between the Steam
client and fumarole.

Today the choice (`settings::SteamKind`) is made only in the Add wizard
(`integration_wizard.cpp`); Steam's Configure page offers the client's mode (Normal, Managed,
Isolated) but not the kind, so switching means removing Steam and adding it again.
Wanted: Steam's Configure page switches between fumarole and the Steam client.
