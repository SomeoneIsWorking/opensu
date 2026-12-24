---
id: 520
title: openSU does not link outside Linux since the Swap screens action
status: resolved
symptom: 'Undefined symbols: "opensu::host::useNextScreen(opensu::host::Screens*)", referenced from ShellApp::router_'
state_items: []
tags: [build, macos, windows, android]
created: 2026-12-24
updated: 2026-12-24
---

# openSU does not link outside Linux since the Swap screens action

Found 2026-12-24 by the Mac's session building e4e662597 there. Nothing here builds for another system before a push.

Cause: `app/shell_app.hpp` calls `host::useNextScreen` on every system (5bb9a0ec7, plan 502), and it was defined in
`host/screens.cpp`, whose library only Linux builds.

Fix: it needs only the `Screens` interface, so it is `host/next_screen.cpp` in a library of its own that every system
builds, as the power limits are. Left: a link on a Mac, and on Windows and Android, seen.

Linked and packaged on macOS at 9b57ef903 on 2026-12-24, its smoke run included. Windows and Android not built since.

Broken again the same day in another file: bc02295c6 replaced `GameSound`'s constructor in `game_sound_none.cpp` instead of
its `adopt`, seen by the Mac's session and fixed. The Linux lint now compiles every `*_none.cpp` it does not build
(`lint.absent_backends`), and refuses that version.
