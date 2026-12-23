---
id: 362
title: Steam cannot be switched between fumarole and the Steam client once added
status: resolved
created: 2026-12-19
updated: 2026-12-23
---

# Steam cannot be switched between fumarole and the Steam client once added

Reported by the player (2026-12-19, Ally): there should be a way to switch Steam between the Steam
client and fumarole.

Cause: `IntegrationSettings::steamRows` (`src/app/integration_settings.cpp`) offered the client's mode
and nothing through fumarole; the choice (`settings::SteamKind`) was made only in the Add wizard.

Fix: Steam's Configure page starts with Steam games through (fumarole or Steam client). A pick opens
the wizard's own steps (`IntegrationWizard::switchSteam`): fumarole signed in takes over at once,
signed out asks for its sign-in first, and the client asks for its mode where there is a choice.
Checked by `integration_flow` and `settings_controller`.

Shown on Fedora on 2026-12-22 (0.7.2-494): the row on Configure, and the step it opens.

Shown 2026-12-23 in a hidden run on Fedora with a stand-in fumarole: Steam client asked for its mode and took
over; back to fumarole, the toast said "Steam games come through fumarole, signed in as standin", and Steam's
games were listed again.
