---
id: 201
title: Zuma's Revenge copied from the Ally stops at "Invalid command line parameter: -changedir"
status: resolved
created: 2026-12-03
updated: 2026-12-08
---

# Zuma's Revenge copied from the Ally stops at "Invalid command line parameter: -changedir"

Status: fixed 2026-12-08 (fumarole 3d9f7d1; Cause, below).

Reported 2026-12-03 (Fedora desktop, eb039121), a screenshot of a Windows message box
"Invalid command line parameter: -changedir" with OK, and: "and it didn't run".

## Observed

Zuma's Revenge (Steam 3620), copied from bazzite with Copy to this device into fumarole's apps
folder, starts through fumarole under GE-Proton11-16 (12:17:55), shows a window (12:18:36), and
that window is the message box; the game ends at 12:18:50.

## Expected

The copied game runs, as it would from Steam.

## Known so far

Owner: fumarole's launch (`~/repo/fumarole`, `src/launch/wine_launch.*`), not Painted Wall: the
command Painted Wall hands over is `fumarole launch 3620`.

- fumarole's plan runs `fumarole-launch.exe` with `ZumasRevenge.exe` and no arguments (launch
  option 0, no arguments), so `-changedir` comes from inside the game's folder: it carries
  PopCap's `drm` folder and `PopInstallStub.exe`, which relaunch the game.
- `-changedir` is the PopCap framework's own option, found in `ZumasRevenge.exe`. A run of the
  copy in a private headless Gamescope with `WINEDEBUG=+process` (same GE-Proton11-16) shows the
  DRM wrapper `ZumasRevenge.exe`, started with no arguments, starting
  `C:\ProgramData\PopCap Games\ZumasRevenge\popcapgame1.exe` with the command line
  `" -changedir="Z:\...\Zuma's Revenge\"`: the quoted argument starts with a space, and the
  folder's trailing `\"` escapes the closing quote, so popcapgame1 reads ` -changedir=...` and
  refuses it.
- On the Ally the Steam install runs (2026-12-03, launched through `/game/launch steam:3620`, the
  loading screen shown), so the failure is in the copy run through fumarole.
- fumarole's `fumarole-launch.exe` (`src/launcher/main.cpp:run`) starts the game with
  `CreateProcessW(game, <its own arguments after its name>)` and inherits the working directory
  fumarole chdir'd to (the game's folder); nothing there adds `-changedir`.
- `ZumasRevenge.exe` holds the literal `-changedir="` and appends the folder and a closing quote
  itself. Only the copy run through fumarole takes that relaunch into
  `ProgramData\PopCap Games\...\popcapgame1.exe`; the Steam install on the Ally does not show the
  message. Next: what the wrapper checks before taking PopCap's own DRM path (the Steam client it
  looks for), decompiled from `ZumasRevenge.exe`.

## Cause (2026-12-08, from `ZumasRevenge.exe`)

Reproduced on Fedora through `/game/launch steam:3620` (GE-Proton11-17, umu-run, GAMEID
`umu-3620`): the same message box. The PopCap wrapper adds `-changedir="<folder>"` to
popcapgame1's command line (`0x409a37`) only when `properties/partner.xml` sets `VistaCompliant`
(true in this game; flag `0x5cb755`, read at `0x406146`) and `GetVersionExA` reports Windows 6 or
later (`0x4d7390`). It builds the folder with a trailing `\` (`0x408f0d`), so the closing quote is
escaped (`\"`) and popcapgame1 refuses the value. This is the game's own defect, not fumarole's: it
breaks on Windows Vista and later too (ProtonDB 3620), and the known remedy is a `-changedir`
argument given to the wrapper, which umu-protonfixes applies to Plants vs. Zombies
(`gamefixes-steam/3590.py`, `util.append_argument('-changedir')`). umu-protonfixes has no fix for
3620, and none under `gamefixes-umu/umu-3620.py`, the name a GAMEID of `umu-3620` is looked up by.

Fixed in fumarole 3d9f7d1 (`src/launch/popcap_wrapper.*`): a game whose `partner.xml` sets
`VistaCompliant` gets `-changedir`. Wine launches on every host share it, the Mac's too.
GE-Proton's protonfixes are not used, because the Mac does not run them.

Shown on Fedora 2026-12-08: `/game/launch steam:3620` started `ZumasRevenge.exe -changedir`, the
wrapper relaunched `popcapgame1.exe -changedir ...`, and the game showed its "Click to continue"
title screen with no message box.
