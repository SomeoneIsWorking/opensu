---
id: 238
title: Eden asks to update before a game can be played
status: resolved
created: 2026-12-06
updated: 2026-12-06
---

# Eden asks to update before a game can be played

The player, 2026-12-06 (Fedora desktop): Eden on Fedora still asks to update, so it cannot be
played.

## Observed

A Switch game launched from Painted Wall on Fedora starts `~/AppImages/eden_nightly.appimage`, which
asks to update before the game; the game cannot be played. Painted Wall writes
`~/.config/eden/qt-config.ini` for the launch, which already holds `check_for_updates=false`.

## Expected

The game starts; Eden's updates come through Painted Wall, never as a question at launch.

## Cause

Not Eden's own check: the nightly AppImage (pkgforge's packaging) runs `bin/10-self-updater.hook`
from its `AppRun.sh`, which asks through kdialog ("A new version of eden_nightly.appimage is
available. Do you wish to update?") before Eden starts. Painted Wall's launch environment
(`launch::ChildEnvironment`) did not set the hook's documented opt-out, `DISABLE_AUTO_UPDATES=1`.

## Fix

Every program Painted Wall starts gets `DISABLE_AUTO_UPDATES=1` unless the launch sets it itself.
Shown on Fedora 2026-12-06: Metroid Dread launched through `/game/launch` started Eden with the
variable in its environment and no kdialog; `process_launcher_test` checks it in a started program.
