---
id: 530
title: Installing a Steam game on the tablet fails with "Steam is not running"
status: resolved
symptom: Install on Zuma's Revenge shows "Couldn't install Zuma's Revenge. Steam is not running."; 45 Steam games instead of 409
state_items: [S077]
tags: [android, steam, fumarole, install]
created: 2026-12-24
updated: 2026-12-24
---

# Installing a Steam game on the tablet fails with "Steam is not running"

Reported on the MatePad on 2026-12-24: Install on Zuma's Revenge answers that Steam is not running, on a device that has
no Steam client.

## Cause

- Steam began leaving the text out of its app info answers, and `fumarole library` dropped every such app, so openSU
  got 45 games of 409 and no longer knew Zuma as fumarole's (fumarole `docs/issues/library-short-app-info-empty.md`).
- `src/app/installs.cpp:runInstall` gave every Steam game outside that list to the Steam client's job, which can only
  fail where no client runs.

## Fix

- fumarole f4f7dfd takes the missing texts from Steam's web host and keeps them by checksum; a list it cannot complete is
  an error, and openSU then keeps its last one.
- `runInstall` gives a Steam game to fumarole whenever no Steam client runs or is starting, as updates and file checks
  already did.

Shown on the MatePad on 2026-12-24 (22:36) with openSU 0.7.2-835: Zuma's Revenge installed from its page in half a minute,
Play started it, and it reached its title screen in Hi-Res over the whole screen.
