---
id: 385
title: A Steam client launch waits forever on a licence agreement the player never sees
status: open
created: 2026-12-20
updated: 2026-12-23
---

# A Steam client launch waits forever on a licence agreement the player never sees

Seen 2026-12-20 on the Ally (Steam client, isolated mode): I Am Fish was installed outside
openSU's install wizard, so its EULA was never accepted. Play ran `steam -applaunch 1472560`,
Steam's log showed the launch waiting on ShowEula, and nothing appeared: Gamescope hides Steam's
windows, and openSU's launch path does not handle a pending EULA (only the install wizard does,
through `SteamClient.Apps.LoadEula`/`MarkEulaAccepted`).

Expected: the launch shows the agreement in openSU and continues once the player accepts it, as
the install wizard does.

## Cause

`steam::LaunchActivity`'s recorder (`src/steam/launch_activity.cpp`) listened to Steam's launch
tasks but not to `RegisterForGameActionUserRequest`, where Steam asks its UI for `ShowEula`. So
`Handoff::awaitSteamWindow` saw a launch under way and waited on it without end.

## Fix

The recorder keeps what a launch asks for. While it is `ShowEula` and openSU owns the client
(Managed, Isolated), the launch asks the player over its card: Accept records the agreements
(`LoadEula`, `MarkEulaAccepted`) and sends the launch on (`ContinueGameAction(<action>, "ShowEula")`,
the calls Steam's own dialog makes); Decline cancels the launch. In Normal mode Steam's own dialog
is on the desktop. Covered by `handoff_test`, `devtools_test` and `game_launch_test`.

2026-12-23: the question could never show before today. Steam's `RegisterForGameActionUserRequest` calls back
with the action, the game, "LaunchApp", the request and its details, and the recorder in
`src/steam/launch_activity.cpp` kept the third as the request. It now keeps the fourth, and
`src/steam/launch_questions.cpp` turns each request into a question: the agreement, a cloud conflict or failed
sync, a pending cloud session elsewhere, controller settings that could not sync, another session playing, an
install script running, a CD key and a game's several launch options. Steam's notices with nothing to choose
are passed on. The answer goes back through `SteamGate::answerLaunch`. Checked by `steam_devtools`, `handoff`
and `game_launch`, and by running the recorder against a stand-in SteamClient.

Left to show, and only the player can: Play a Steam game whose agreement is not accepted (an app with a EULA
installed outside openSU's wizard), with Steam set to the client in Managed or Isolated mode. The question
shows over the card, and Accept, which accepts it on the account, starts the game.
