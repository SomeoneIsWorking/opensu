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
`GET /state` and the browser extension's sign-in code has to carry it. `--play` handing a game to a running openSU
and `tools/deploy/restart_if_idle.sh` read it from its file. Hidden runs ask for none: they are the caller's own.

Left open: openSU on Android, whose other apps reach the port too (`docs/caveats.md`).
