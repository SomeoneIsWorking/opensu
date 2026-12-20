---
id: 385
title: A Steam client launch waits forever on a licence agreement the player never sees
status: open
created: 2026-12-20
---

# A Steam client launch waits forever on a licence agreement the player never sees

Seen 2026-12-20 on the Ally (Steam client, isolated mode): I Am Fish was installed outside
openSU's install wizard, so its EULA was never accepted. Play ran `steam -applaunch 1472560`,
Steam's log showed the launch waiting on ShowEula, and nothing appeared: Gamescope hides Steam's
windows, and openSU's launch path does not handle a pending EULA (only the install wizard does,
through `SteamClient.Apps.LoadEula`/`MarkEulaAccepted`).

Expected: the launch shows the agreement in openSU and continues once the player accepts it, as
the install wizard does.
