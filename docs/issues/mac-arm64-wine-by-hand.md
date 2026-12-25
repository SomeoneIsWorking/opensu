---
id: 553
title: The Mac's arm64 Wine has to be put in place by hand
status: resolved
symptom: openSU on Apple silicon downloads only the Rosetta GE-Proton build; the arm64 Wine releases are neither offered nor updated
state_items: []
tags: [macos, wine]
created: 2026-12-25
updated: 2026-12-25
---

# The Mac's arm64 Wine has to be put in place by hand

Reported 2026-12-25 by the Mac's Wine session, after moving the player's M2 Mac to release
`wine-arm64-1a76d2f-fex-abc1333`: LIMBO ran from openSU there. The runner was unpacked by hand,
`wineRunner` points at it and `keepGeProtonCurrent` is off, so that Mac gets no Wine updates.

Cause: `src/library/ge_proton.cpp` knows one kind of macOS release, `GE-Proton<n>-<n>-macos-<n>` for x86_64.

## Fixed 2026-12-25, shown on a Mac 2026-12-26

- `library/ge_proton` has a second line of releases, the arm64 Wine, beside this machine's own. Settings ›
  Wine has Get the arm64 Wine, or on an older macOS what it needs (told by the kernel's version, which macOS
  does not alter for older programs). It is then a runner to pick; Automatic stays with the Rosetta build.
- A check follows the line the games' runner is on. On the arm64 one a newer release is downloaded and the
  pick moves to it, unless the player picked an older build; the Rosetta line is not asked for. A Mac on the
  Rosetta build stays there, and its arm64 build is updated too if it has one.
- A copy unpacked by hand (in the runners folder, or in a folder named as the release) that is the pick is
  taken over at the next check, also with updates turned off, and updates are on from then. A copy elsewhere
  under another name keeps the Mac on the arm64 line but is left to whoever built it.
- Each line keeps its newest two builds. The release index and the API's answer are read by publishing date,
  and the index keeps the newest of each kind, so that many arm64 releases never push the Rosetta one out.
- openSU's own prefixes keep the saves with the rules fumarole has, now in Lucent (`wine_prefix`), on Linux
  too: Proton's and another Wine's user name lead to one folder, and a Wine for another processor has
  `<prefix>-arm64` or `-x86_64` with the same saves and the games' registry settings.
- fumarole's games no longer get Mono turned off by openSU: fumarole decides that itself, and .NET Framework
  games need it on.

Shown by tests on made release lists and archives (`mac_wine`, `wine`, `emulator_release`). Left: a .NET game
from GOG or Epic on the arm64 Wine, issue 565.

## As it was planned

1. openSU lists, downloads and updates the arm64 releases on Apple silicon, and takes over the copy placed
   by hand.
2. It becomes the default there only once these are settled, since each would break a player's games:
   - saves stay behind when a prefix moves from Proton's Wine (`users/steamuser`) to another
     (`users/<login>`). Steam games: done in fumarole 22466a6 (`docs/issues/saves-stranded-by-runner-change.md`), which
     also gives a Wine that cannot open the prefix its own, `<data>/prefix-arm64` or `-x86_64`, with the same saves;
     not yet run on a Mac. openSU's own prefixes (GOG, Epic, added games) still need the same;
   - a prefix GE-Proton made breaks LIMBO on the arm64 Wine, and .NET Framework 4 does not install, so
     .NET and XNA games do not start: geproton-mac issue 12.

## A copy newer than the release list

Seen on a Mac on 2026-12-26: a hand-placed copy of the newest release, in a folder with a name of its own,
was moved to an older one, since the published release index was hours behind. `WineRunners::update` took
any hand-placed copy over without asking which was newer. It now leaves one alone whose files were written
after the listed release came out (`ge_proton::madeAfter`), until a later release is listed. The index was
refreshed too.

## The Rosetta runner stays

2026-12-25, as told by the Mac's Wine session: the user wants no Rosetta runner on their own Mac. openSU
keeps offering it to others beside the arm64 ones. A Mac whose chosen runner is an arm64 one is updated
along the arm64 releases and never given a Rosetta runner instead.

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

Shown on the player's M2 Mac on 2026-12-26 (ada3816f6), with the real release list: an older copy moves to the
current release with updates left on and no Rosetta build taken, a copy newer than the list is left alone, and one
named as the release is recognised. Two Windows programs switched between Rosetta and arm64 kept their
files and registry values each time, on a prefix per kind of Wine. LIMBO reaches its title; Dust does too, but see 570.
