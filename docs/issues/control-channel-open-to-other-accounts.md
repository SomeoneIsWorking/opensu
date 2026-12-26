---
id: 435
title: Any account on the machine can command the player's openSU
status: resolved
symptom: another local user can start a game, with sound, in the player's session through port 7311
state_items: [S012]
tags: [control-channel, accounts]
created: 2026-12-23
updated: 2026-12-23
---

# The control channel took commands from every local account

Asked for 2026-12-23, when the agents' work on the Ally moved to an account of its own that must not reach the
player's speakers, pads or screen.

Cause: `ControlChannel` listens on a loopback TCP port, which every account of the machine can connect to, and
`ControlChannel::handle` asked nothing of the caller. A web page in the player's browser could post to it as well.

Fix: each start makes a token (`src/app/control_token.*`) that only the player's account can read, and every request but
`GET /state` has to carry it. The browser extension has no file to read, so a store's code is taken without the token
only for 15 minutes after openSU opened that store's page in the player's browser (`StoreSignIn::awaitsCode`): at any
other time a code from somebody else would sign the player in to an account that is not theirs. On openSU's own stage
the sign-in runs in its own browser, so there the channel takes no code without the token at all. `--play` handing a game to a running openSU
and `tools/deploy/restart_if_idle.sh` read it from its file. Hidden runs ask for none: they are the caller's own.

Left open: openSU on Android, whose other apps reach the port too (`docs/caveats.md`).

Since 2026-12-26 agents may use the player's account on the Ally again, as the user allowed that day for the work on
[576](power-button-sleeps-a-dark-screen.md) and [577](interface-sounds-stay-muted.md) there.
