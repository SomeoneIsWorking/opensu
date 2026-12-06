# Eden asks to update before a game can be played

Status: open.

The player, 2026-12-06 (Fedora desktop): Eden on Fedora still asks to update, so it cannot be
played.

## Observed

A Switch game launched from Painted Wall on Fedora starts `~/AppImages/eden_nightly.appimage`, which
asks to update before the game; the game cannot be played. Painted Wall writes
`~/.config/eden/qt-config.ini` for the launch, which already holds `check_for_updates=false`.

## Expected

The game starts; Eden's updates come through Painted Wall, never as a question at launch.
