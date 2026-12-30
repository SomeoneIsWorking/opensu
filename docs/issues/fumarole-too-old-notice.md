---
id: 523
title: A fumarole older than openSU is only complained about, with no way to update it
status: investigating
symptom: a red notice says "The fumarole here is too old to list Steam's games. Update it." and nothing in openSU updates it
state_items: []
tags: [steam, fumarole, mac, install]
created: 2026-12-24
updated: 2026-12-30
---

# A fumarole older than openSU is only complained about, with no way to update it

Seen by the user on the Mac on 2026-12-24, who asked what the notice is and why it is there at all.

openSU reads the account's Steam games with `fumarole library`, one sign-in for everything. `fumarole` is a program of its
own beside openSU, so an update of openSU alone can leave one that does not know that command yet: it exits with 2 and
`library/fumarole_installs.cpp:Installs::library` throws `TooOld`. The Mac's openSU was updated for its tests and its
fumarole was not.

Cause behind it: nothing installs or updates fumarole for the player. It has no releases, openSU looks for it on `PATH`,
and the notice asks for something the player has no button for.

Decided 2026-12-24: openSU's packages for Linux and the Mac carry a fumarole pinned by checksum, so the two always match
and nothing is left to update or explain. fumarole is openSU's own Steam layer under the same licence, not a runner or an
emulator, which stay downloads. Windows has no fumarole program; Android's packages from GitHub carry one since plan 82.

Done:
- fumarole builds with its libraries inside (its plan 35): only the C library is needed.
- `config.cpp:read` searches the package's `libexec/opensu/fumarole` before `PATH`; a source build has no such folder and
  goes on with the one on `PATH`. Its data and account stay where they are.
- The notice, now possible only for a fumarole from `PATH`, says what fumarole is and which program is the old one
  (`fumarole_installs.cpp:olderWords`), the same in the library, Friends and the Workshop.
- fumarole 0.1.0 is published (2026-12-25, built from its 05b1a95) and `tools/package/fumarole.py` names both packages
  with their checksums; both were fetched from the release and unpacked by it. An AppImage with an earlier build of it
  starts, and its fumarole runs, on Fedora 44 and Ubuntu 24.04 (2026-12-24).

- fumarole 0.1.3 (2026-12-30, built from its 7ca52fe) is what the Linux and Android packages carry since; both were fetched from the
  release and unpacked, and no package of openSU was built with it yet.
- The Mac app carries fumarole 0.1.1 (2026-12-30, built from its 0e627c4, the first with a macOS package) in
  `Contents/libexec/opensu/fumarole`, inside the app's signature; the package's smoke run starts it.
