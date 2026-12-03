# Zuma's Revenge copied from the Ally stops at "Invalid command line parameter: -changedir"

Reported 2026-12-03 (Fedora desktop, eb039121), a screenshot of a Windows message box
"Invalid command line parameter: -changedir" with OK, and: "and it didn't run".

## Observed

Zuma's Revenge (Steam 3620), copied from bazzite with Copy to this device into fumarole's apps
folder, starts through fumarole under GE-Proton11-16 (12:17:55), shows a window (12:18:36), and
that window is the message box; the game ends at 12:18:50.

## Expected

The copied game runs, as it would from Steam.

## Known so far

- fumarole's plan runs `fumarole-launch.exe` with `ZumasRevenge.exe` and no arguments (launch
  option 0, no arguments), so `-changedir` comes from inside the game's folder: it carries
  PopCap's `drm` folder and `PopInstallStub.exe`, which relaunch the game.
- Not yet known whether it runs on the Ally through Steam (its page there said Never played).
