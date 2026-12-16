---
id: 316
title: openSU does not start when the Ally boots opensu-os
status: resolved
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

## The user's decision (2026-12-16, Ally)

- The Ally is to boot into openSU's session, with the way to the desktop in openSU's Power list.
- A restart returns to whichever session was in use last, openSU or the desktop. The desktop needs
  its own way back to openSU.
- For now the Ally stays on the desktop. Session mode is installed and both switches are proven
  across a reboot, but the remembered session is left on the desktop. The default is the desktop
  until the user says otherwise.

## Built: the selector under plasmalogin (2026-12-16)

`opensu-session-select` reads `display-manager.service`. Under plasmalogin it reads plasmalogin's
autologin from `/usr/lib/plasmalogin/plasmalogin.conf.d`, `/etc/plasmalogin.conf.d` and
`/etc/plasmalogin.conf`, then writes `/etc/plasmalogin.conf.d/zz-opensu-session.conf`. Without
autologin it refuses and writes nothing. `restore` removes the SDDM drop-in and the plasmalogin
drop-in (since emptied instead, as below). `session_scripts_test` runs it against the Ally's files. The Ally's sign-in is unchanged:
whether it boots into openSU's session is the user's choice.

## Proven on the Ally (2026-12-16, opensu-os image with `Relogin=true`)

- Reboot with openSU selected: the sign-in was openSU's session (`loginctl`: `Desktop=gamescope`,
  Gamescope running `opensu --session`, the control channel answering).
- Power › Switch to desktop (`/guide/pick power.toDesktop`): one relogin, into Plasma.
- Switch to openSU from the desktop first came back to Plasma. plasmalogin builds its config once,
  listing the conf.d files present when it starts (`PlasmaLogin::config()`), and later rereads only
  those, so a drop-in the selector created afterwards was never read. Now restore empties the
  drop-in instead of removing it, and install-session.sh places it empty under plasmalogin. With the
  drop-in in place at boot, the switch relogged once, straight into openSU, 21 s after the switch.
- Reboot with the desktop selected: the sign-in was Plasma. The Ally was left on the desktop, the
  drop-in empty.
- Still open on the image side: a relogin into Plasma sometimes retries for seconds while
  startplasma exits 4 (37 tries in 11 s), until the old session has gone; it always ends on the
  desktop.

## How to check

On the Ally, after the choice: reboot, `loginctl` shows the session `opensu`, and openSU's log
starts within the boot.
