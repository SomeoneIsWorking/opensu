---
id: 565
title: A .NET game from GOG or Epic, or an added one, does not start on the Mac's arm64 Wine
status: open
symptom: the arm64 Wine has no Mono, and openSU installs no .NET Framework in its own prefixes
state_items: []
tags: [macos, wine]
created: 2026-12-25
updated: 2026-12-25
---

# A .NET game from GOG or Epic, or an added one, does not start on the Mac's arm64 Wine

Found by reading, not by a run: `wine-arm64-df571d4-fex-829c048` has no `share/wine/mono`, so openSU starts it
with `mscoree` off (`missingAddOns` in `library/wine.cpp`), as Wine would otherwise offer the download in a
window. Steam's games are fine: fumarole installs the .NET Framework their depots bring, and XNA ones run on
the runner's FNA (`fna/fna-launch.exe`).

## To do

The .NET Framework or Mono for openSU's own prefixes on that Wine, fetched as fumarole fetches it, and FNA for
XNA games; `mscoree` then on in a prefix that has it.
