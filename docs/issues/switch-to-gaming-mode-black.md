---
id: 334
title: Switch to Gaming Mode leaves the Ally on a black screen
status: resolved
symptom: after Switch to Gaming Mode on the Ally's desktop, the screen stays black and no session starts
state_items: []
tags: [session, ally, opensu-os]
created: 2026-12-16
updated: 2026-12-16
---

# Switch to Gaming Mode leaves the Ally on a black screen

The player, 2026-12-16, on the Ally (image df662836, openSU fd3df8bea): Switch to Gaming Mode turned
the screen black. At 21:45:27 openSU's session mode ended the desktop session ("ending the desktop
session for openSU"), and Plasma stopped. `/etc/plasmalogin.conf.d/zz-opensu-session.conf` set
`Session=opensu`, but plasmalogin started no new session and showed no greeter. The seat stayed
empty until the coordinator restarted `plasmalogin` at 21:47, which auto-logged in to the openSU
session.

Likely cause, to confirm: plasmalogin auto-logs in only when it starts, so after a logout it needs
the relogin setting (SDDM's `[Autologin] Relogin=true`) or session mode has to ask the login manager
for the new session. To find: what plasmalogin supports, and which owner sets it (opensu-os's
autologin drop-in or openSU's session select).

The player also finds the Switch to Gaming Mode gamepad icon ugly and wants a new icon in openSU's
own style.

## Icon

`assets/icons/opensu-gaming-mode.svg` is now openSU's own drawing: a gamepad in the mark's light
grey on the app icon's dark tile, its D-pad cut out and its face buttons the mark's four rounded
squares, the top-left one the gradient ring. Same icon name, so the switch entry and Bazzite's kept
shortcut pick it up on install.

## Cause

Not openSU's selector or opensu-os's autologin drop-ins: both were right (`Relogin=true`,
`Session=opensu`), and every switch earlier that day relogged in. At 20:47 an agent's greeter proof
opened plasmalogin's greeter with the seat's `SwitchToGreeter` and ended it with
`loginctl terminate-session`. plasmalogin (6.8.4, `Greeter::onHelperFinished`) stops a greeter's
`Display` only on a session or tty error, so that display stayed in the seat; when Plasma ended at
21:45:32, `Seat::displayStopped` saw it still listed and only switched to its dead VT instead of
starting a new autologin display. Recorded and fixed at the owner as opensu-os issue 24: a greeter
proof ends by restarting plasmalogin while the Ally is idle (opensu-os `AGENTS.md`).

## Shown

2026-12-16 on the Ally after a reboot into image `ec62f229` (a fresh plasmalogin), openSU
0.7.2-238 and 0.7.2-239: Switch to desktop from openSU's Guide menu signed in to Plasma (22:12),
and Switch to Gaming Mode from the desktop (`opensu --switch-to-session`, the entry's Exec) ended
Plasma and signed in to openSU's session (22:13:53); the round trip again at 22:20. Ends in openSU's
session. The new icon on the desktop and in KRunner's search for "Gaming Mode":
`~/agents/opensu/334/desktop.png` and `menu.png` on the Ally.
