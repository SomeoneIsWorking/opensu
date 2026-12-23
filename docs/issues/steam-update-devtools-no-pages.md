---
id: 199
title: Updating a Steam game fails: DevTools listed no pages
status: resolved
created: 2026-12-03
updated: 2026-12-23
---

# Updating a Steam game fails: DevTools listed no pages

Reported 2026-12-03 (Fedora desktop, the installed build d03f63da started from the menu), a
screenshot of the toast with ":(": "cannot update Terraria: Steam would not start 105600 now: Steam
DevTools listed no pages"

## Observed

Asking openSU to update Terraria (Steam app 105600) fails with that toast.

## Expected

The update starts through Steam and its progress shows on Downloads.

## Cause (2026-12-03, Fedora)

Port 8080 is qBittorrent's (`ss -ltnp`: `*:8080 qbittorrent`). Steam starts its web helper with
`--remote-debugging-address=127.0.0.1 --remote-debugging-port=8080`, which cannot bind beside it,
so `steam/devtools` asks qBittorrent's web UI for `/json` and gets "Not Found": no pages. Every
Steam read through DevTools (downloads, launches, installs, updates) fails on a machine whose 8080
is taken.

## Decision (2026-12-04, Fedora desktop)

The user: Fedora can switch to fumarole too. Fedora's Steam integration runs through
fumarole, as the Ally's does, so no Steam client and no DevTools port are needed there.

2026-12-23: carried out. Fedora's `settings.json` has `steamKind` `fumarole`, so openSU there starts no Steam
client and asks no DevTools; updates come from fumarole's own check. A machine that keeps the Steam client
while another program holds port 8080 still reads nothing from it.
