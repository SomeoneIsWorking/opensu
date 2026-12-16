---
id: 334
title: Switch to Gaming Mode leaves the Ally on a black screen
status: open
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
