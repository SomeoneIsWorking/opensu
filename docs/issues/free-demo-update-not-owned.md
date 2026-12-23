---
id: 361
title: A free demo fails to update because the account does not own the full game
status: open
created: 2026-12-19
updated: 2026-12-23
---

# A free demo fails to update because the account does not own the full game

Reported by the player (2026-12-19, Ally): a demo failed to update; the full game is not owned,
but the demo is free.

Ally log, 10:03 UTC: `[install:warn] DELTARUNE (Chapter 1 & 2 DEMO) (1690940) failed: app 1690940
is not owned by this account`. Steam gives a free app to any account through a free licence the
client requests (`ClientRequestFreeLicense`); fumarole asks only the account's licence list, so a
free app with no licence on the account is refused.

Cause: `Installer::install` in fumarole (`src/content/installer.cpp`) refused an app missing from the
licence list and never asked for its free licence.

Fix, in fumarole: `account::Licences::obtain` asks Steam for the free licence first. An app that is
not free is refused as not owned and not free.

Left to show, with a fumarole that has the fix: Update on the demo, or `fumarole install 1690940 --os
windows --path <empty folder>`, logs `free licence for app 1690940: granted` and downloads. It adds
the demo to the Steam account.

2026-12-23: the fix is in the fumarole both machines run. Update on the demo is the player's to press, as it
adds the demo to the Steam account.
