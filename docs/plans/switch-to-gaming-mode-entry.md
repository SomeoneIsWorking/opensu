---
id: 328
title: Switch to Gaming Mode in the desktop's start menu
status: planned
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
