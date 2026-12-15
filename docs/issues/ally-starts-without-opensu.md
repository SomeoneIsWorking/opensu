---
id: 316
title: openSU does not start when the Ally boots opensu-os
status: open
created: 2026-12-16
updated: 2026-12-16
---

# openSU does not start when the Ally boots opensu-os

Reported 2026-12-16 (Ally, on the opensu-os image): after a reboot the Ally came up at the Plasma
desktop with no openSU running. Expected: openSU starts at sign-in (opensu-os goal G001: the Ally
boots the image and signs in to openSU's session).

## What starts at sign-in (read on the Ally, 2026-12-16)

- plasmalogin signs `bazzite` in to `plasma` (KDE Wayland). The image's `login-carryover` wrote
  `/etc/plasmalogin.conf.d/opensu-os-autologin.conf` from Bazzite's kept SDDM autologin. That
  autologin's session, `gamescope-session-ogui-steam`, is not on the image, so it fell back to
  `plasma`.
- Nothing in that session starts openSU. `~/.config/autostart` holds only Bazzite's dead
  `ublue-firstboot.desktop`, and `/etc/xdg/autostart` has no openSU entry.
- Session mode was never installed on the Ally: there is no `/usr/local/share/wayland-sessions/opensu.desktop`
  and no `/var/lib/opensu/previous-session`.
- On Bazzite, openSU did not start by itself either. Every run in the kept journals is either a
  launcher start (`app-opensu@<uuid>.service`) or an agent's unit.

## Cause

Neither openSU nor the image does anything to start openSU at sign-in. There is a second gap behind
that: `packaging/opensu-session-select.sh` only writes SDDM's files (`/etc/sddm.conf.d`,
`/var/lib/sddm/state.conf`), and plasmalogin, the image's display manager, reads neither. So
Install session mode and then Switch to session mode would log out and come straight back to Plasma.

## Proper fix

1. `opensu-session-select` writes the autologin session for the display manager that runs:
   `/etc/plasmalogin.conf.d/zz-opensu-session.conf` under plasmalogin (it sorts after
   `opensu-os-autologin.conf`); `restore` removes it.
2. Choosing openSU's session as the Ally's sign-in, through Power › Switch to session mode once
   session mode is installed, changes what the family's Ally boots into. That choice is left to
   the user.

## How to check

On the Ally, after the choice: reboot, `loginctl` shows the session `opensu`, and openSU's log
starts within the boot.
