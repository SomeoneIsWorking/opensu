---
id: 553
title: The Mac is offered the Rosetta Wine, and its arm64 one has to be put in place by hand
status: open
symptom: openSU on Apple silicon downloads only the Rosetta GE-Proton build; the arm64 Wine releases are neither offered nor updated
state_items: []
tags: [macos, wine]
created: 2026-12-25
updated: 2026-12-25
---

# The Mac is offered the Rosetta Wine, and its arm64 one has to be put in place by hand

Reported 2026-12-25 by the Mac's Wine session, after moving the player's M2 Mac to release
`wine-arm64-1a76d2f-fex-abc1333`: LIMBO ran from openSU there. The runner was unpacked by hand,
`wineRunner` points at it and `keepGeProtonCurrent` is off, so that Mac gets no Wine updates.

Cause: `src/library/ge_proton.cpp` knows one kind of macOS release, `GE-Proton<n>-<n>-macos-<n>` for x86_64.

## To do

1. openSU lists, downloads and updates the arm64 releases on Apple silicon, and takes over the copy placed
   by hand.
2. It becomes the default there only once these are settled, since each would break a player's games:
   - saves stay behind when a prefix moves from Proton's Wine (`users/steamuser`) to another
     (`users/<login>`). Steam games: done in fumarole 22466a6 (`docs/issues/saves-stranded-by-runner-change.md`), which
     also gives a Wine that cannot open the prefix its own, `<data>/prefix-arm64` or `-x86_64`, with the same saves;
     not yet run on a Mac. openSU's own prefixes (GOG, Epic, added games) still need the same;
   - a prefix GE-Proton made breaks LIMBO on the arm64 Wine, and .NET Framework 4 does not install, so
     .NET and XNA games do not start: geproton-mac issue 12.

## No Rosetta runner any more

Decided 2026-12-25, as told by the Mac's Wine session: no Rosetta runners. geproton-mac dropped that build
(e108e39), so no `GE-Proton…-macos-…` release follows `-14`; those published stay up. openSU on a Mac offers,
downloads and updates the arm64 releases alone, and a Mac with a Rosetta runner from before is moved to
them. A Mac older than macOS 26.4 is told what it needs instead of being given a runner that will not start.

Release `wine-arm64-df571d4-fex-829c048` runs .NET and XNA games (Dust's Windows build to its title) and
LIMBO, also through openSU on the player's own prefix, the saves unchanged; it is the one in use on the
player's Mac. 32-bit programs ran in a copy of a prefix the Rosetta build made, with small programs, no
game. No game was played past its title, and copy-protected ones are untested.

## The releases

As the Mac's session settled them (geproton-mac ec71f24, `docs/plans/0007-arm64-fex.md`):

- Tag `wine-arm64-<wine commit>-fex-<fex commit>`, a GitHub prerelease, so "latest release" never returns
  it. Older `wine-arm64-*` tags without `-fex-` are skipped.
- The runner is `wine-arm64.tar.gz`; `wine-arm64-sdk.tar.gz` is not for players.
- Checked against the asset's SHA-256 digest in GitHub's release API. Ordered by `published_at`.
- Needs macOS 26.4 or later, checked before it is offered.

## Going back to the Rosetta build

Told by the Mac's session on 2026-12-25 from an earlier test, not repeated: once the arm64 Wine has made or
updated a prefix, the Rosetta build cannot open it ("could not load kernel32.dll, status c000007b"). The
saves in it stay readable as files. So a switch or a fallback to Rosetta needs a prefix of its own, with
the saves carried over (fumarole's issue above).

The other direction, geproton-mac issue 12, is fixed in the release above.
