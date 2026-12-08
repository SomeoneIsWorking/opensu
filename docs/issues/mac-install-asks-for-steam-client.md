# Install on the Mac says Steam is not running

Status: fixed.

The player, 2026-12-08 (MacBook Air), a screenshot of Zuma's Revenge's details page ("On fedora",
Not installed, "Play on fedora: Steam · fumarole") after pressing Install: the toast "cannot install
Zuma's Revenge: Steam is not running", and "???????".

Steam comes through fumarole on the Mac too; an install there should go to `fumarole install`, not
wait for the Steam client.

Cause: the Mac's settings had `integrations.steam: true` with no `steamKind`, which
`app/integrations_in_force.cpp:IntegrationsInForce` read as the Steam client; the log showed
`steam=Normal` and "no Steam install found". An unchosen kind now becomes Fumarole when no Steam
client is installed and fumarole is in use (`integration_flow` test `oldSettingsKeepFumarole`).
