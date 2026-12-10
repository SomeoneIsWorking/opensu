---
id: 277
title: "Citron: The release listing cannot be read"
status: resolved
created: 2026-12-10
updated: 2026-12-10
---

# "Citron: The release listing cannot be read"

The player, 2026-12-10 (Fedora, from the Ally's Emulators page): Citron's line said its release
listing cannot be read.

Issue 234 found GitHub answering HTTP 451 for Citron's listing on 2026-12-06: the repository is
blocked there, so no kept listing helps.

Expected: Citron shows its newest release from where Citron publishes it.

## Cause

`assets/emulators.json` lists Citron from `github.com/citron-neo/CI` (`nightly-linux`). GitHub
blocked that repository on 2026-11-16 for a DMCA notice from Nintendo
(github/dmca 2026/11/2026-11-12-nintendo-4.md) and answers HTTP 451, so neither the listing nor
the downloads exist there. With no listing ever read, nothing is kept to fall back on either, so
when the hourly limit was used up (14:13 on the Ally) it said that instead.

## So far

`net::KeptListings` names a 451 for what it is: the Ally's line now reads "Citron: the release
listing cannot be read: the server withholds it for legal reasons (HTTP 451)" (shown in a hidden
run on Fedora, 2026-12-10).

Left, the player's decision: whether Citron stays in the catalog, and from where it would be
downloaded now that its own repository is taken down.

The player, 2026-12-10 (Fedora), unsure about Citron, recalled that the usual 3DS emulator is Azahar,
which has a Libretro core, so no standalone is needed.

Citron is Switch's emulator (yuzu's line), not the 3DS's; Azahar, the 3DS's, is a different
emulator, so its core does not stand in for Citron.

## Fix

Citron's catalog entry (`assets/emulators.json`) has no release source any more, as sudachi's has
none: a copy the player installed still launches, and nothing is listed or downloaded for it. A
hidden run on Fedora, 2026-12-10, logs no Citron line and no unreadable listing.
