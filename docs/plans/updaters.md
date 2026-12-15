---
id: 111
title: openSU updater, and a system updater for the openSU distro
status: planned
created: 2026-11-27
---

# openSU updater, and a system updater for the openSU distro

The player (2026-11-27, Ally): openSU needs an updater, and a system updater too if the openSU distro
is made.

- openSU updates itself: it finds a newer release of its own package (AppImage, the platform
  installers, the APK) and installs it, the running copy replaced at the next start.
- The openSU distro (`docs/ideas.md`, "An openSU distro"), if it is made, gets a system updater in
  openSU for the OS image itself.

The player again, 2026-12-15 (Fedora), asking whether it exists yet: one updater with several jobs.
openSU updates itself as an app; running on the openSU OS image (`opensu-os`, now booted on the
Ally) it also updates the OS (bootc); and it may update the player's Flatpak apps as well.
The same day: the player's phone runs a very old openSU build; with the updater it updates from
openSU itself instead of an install over wireless adb, so the Android APK's self-update comes first.
Also that day: one Updates screen lists every available update, games' and the system's, split
into tabs so each kind stays apart (games, openSU, the OS, Flatpaks).
