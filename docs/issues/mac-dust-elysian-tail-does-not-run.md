# Dust: An Elysian Tail does not run on the Mac

Status: open.

Reported by the player (2026-12-01, Mac):

> last time I used Mac I tried to play Dust: Elysian Tale but it couldn't run

Read from the Mac's logs (2026-12-01, through `mac-rc`): the Windows build installed by
fumarole, run with GE-Proton11-12-macos-x86_64 on 2026-11-28. Two faults, both fumarole's:

- The game's `steam_api.dll` asks for `SteamClient012`, which fumarole's `steamclient.dll` does
  not serve (fumarole `docs/issues/steamclient-old-interfaces.md`); the game exits with no window.
  Painted Wall took Wine's "Wine Mono Installer" window for the game's.
- The exit's cloud upload was refused (EResult 29) and every later launch stops on the same upload
  before Wine starts (fumarole `docs/issues/refused-cloud-upload-blocks-launch.md`).
