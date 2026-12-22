---
id: 328
title: Switch to Gaming Mode in the desktop's start menu
status: done
created: 2026-12-16
---

# Switch to Gaming Mode in the desktop's start menu

The user, 2026-12-16 (relayed by the coordinator, about the Ally): the desktop's start menu should
have a "Switch to Gaming Mode" entry.

Design:

- One entry, written by its one owner (`host/session_mode`, `switchEntry`), named "Switch to
  Gaming Mode", with openSU's icon, in the System category so Kickoff lists it plainly and finds it
  by "Gaming".
- It starts `opensu --switch-to-session`, as the entry named "Switch to openSU" does now.
- An entry another openSU wrote, or an older openSU wrote with another name, is not the installed
  one, so the desktop's Power offers Install session mode again to bring it up to date.
- The image (opensu-os) does not ship openSU: openSU installs in the home and session mode's root
  step puts the entry in `/usr/local/share/applications`, so the image needs no change.

Shown when: on the Ally, Kickoff lists Switch to Gaming Mode (searching "Gaming" finds it), and
activating it ends Plasma and logs in to openSU's session.

Later the same day (relayed): the entry's icon is apart from the app's, port-assets' gamepad
(`devices/gamepad.svg`), and the app icon (hicolor `opensu`) becomes the mark on a dark filled
tile, drawn by the opensu-os agent; the bare mark stays opensu-os's start-menu button and the tray's.

2026-12-22: the user wants the white icon back as openSU's own; a start menu may have an icon of its own.
`opensu-app.svg` is gone and `opensu.svg` is the app icon again everywhere. The Android TV banner stays
dark, with the white icon on it. The start-menu button is opensu-os's.

## Built

- `host::switchEntry`: Switch to Gaming Mode, `Categories=System;`, keywords openSU, Gaming,
  Session, `Icon=opensu-gaming-mode`. `installed()` wants the switch entry to be exactly what this
  openSU writes, so an older entry brings back Install session mode.
- `assets/icons/opensu-gaming-mode.svg` (a gamepad on the app icon's tile, its face buttons the mark; issue 334) and
  `opensu-app.svg` (installed as `opensu`; the macOS icon and the Android adaptive layers follow it);
  `tools/check/versioned.py` places every installed icon in `<prefix>/share`.
- Found while proving it: on a versioned install the entries named the version's folder
  (`lib/opensu/<version>/bin/opensu`), which a later update deletes. Session paths now start
  `update::VersionedInstall::command()`, `<prefix>/bin/opensu`.
- The desktop shortcut stays as it is: `tools.check install` already writes it on every install.

## Shown (2026-12-16, the Ally)

The new build staged the root step (a hidden run's Install session mode logs it), which ran through
`sudo` in place of pkexec: `/usr/local/share/applications/opensu-switch-to-session.desktop` reads
Switch to Gaming Mode, starting `~/.local/bin/opensu --switch-to-session`. Kickoff's search for
"gaming" listed Switch to Gaming Mode with the gamepad icon (`scratch/xone-row/kickoff-gaming.png`);
Enter on it ended Plasma and plasmalogin started `opensu --session` on seat0 (`ally-session.png`);
Power › Switch to desktop brought Plasma back.
