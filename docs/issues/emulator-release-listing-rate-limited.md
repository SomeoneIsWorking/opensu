---
id: 234
title: Emulators: "the release listing cannot be read"
status: resolved
created: 2026-12-06
updated: 2026-12-06
---

# Emulators: "the release listing cannot be read"

The player, 2026-12-06 (ROG Ally, by its log): the Emulators page said Cemu's release listing cannot be read.

## Observed

The Ally's log, 2026-12-06 17:40: `Cemu: the release listing cannot be read: HTTP 403`, and the same
for Azahar, mGBA, xemu, Xenia Canary and the rest (23 lines since 17:00); Citron answers HTTP 451.

## Expected

Each emulator shows its newest release, or the one last read, and a refusal says what happened.

## Cause

GitHub answers 60 requests an hour without an account, counted per address, and the Ally and the
Fedora desktop share one. `library::roms::EmulatorRelease::latest` asked for every emulator's
listing afresh at each start (about 20), so a few restarts in an hour used the limit up and every
listing after that was refused (`x-ratelimit-remaining: 0`). Citron's 451 is GitHub blocking that
repository, not the limit.

## Fix

`net::KeptListings` keeps each listing with its ETag under `<cache>/release-listings`, asks again
with `If-None-Match` and takes the kept one on 304, and answers from it when the server refuses for
its limit or cannot be reached; with nothing kept a refusal for the limit says until when.
`EmulatorRelease` reads every listing through it (emulators, GE-Proton, umu, the romset lists).
Shown on the Ally 2026-12-06: the first start kept every listing it could read; the next, with the
limit used up again, logged "the server's hourly limit is used up until 22:17; the listing kept
answers" for each and no emulator warned.
