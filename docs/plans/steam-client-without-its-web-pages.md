---
id: 537
title: A light replacement for the Steam client, without its Chromium, for games that need it
status: in-progress
created: 2026-12-25
---

Asked on 2026-12-25, after issue 536: if games that need the real Steam client are such a problem, add another Steam
choice that is only Steam, without `steamwebhelper`, which struggles under Wine.

The same day: the Steam client itself will not be used at all. Any lighter replacement without its Chromium parts will do.

Why, in short (the same day): Steam is bulky and awkward to build on, on macOS above all, where it will not download a
game's Windows build. A patch for that exists, but patching Steam is ruled out for good.

## Design

- Valve's files are used as Valve ships them, never patched.
- For a player whose Steam games come through fumarole: openSU does not open the Steam client for these games by itself.
  The integration that runs games through the Steam client stays as it is for those who choose it.
- The real client answers the game, so its copy protection is satisfied and nothing is imitated. It runs beside the game
  under the same Wine, so it serves Linux, Android and macOS alike.
- No web pages: openSU is the interface, and the sign-in is the one the player already gave.
- To settle first: whether Valve's `steamclient` in a small host program is enough, or `steam.exe` itself is needed; how it
  signs in with the kept sign-in; what it costs in memory beside a game on the tablet.
- Proof: Lara Croft and the Guardian of Light reaches its menu.

## Found so far (2026-12-25, from the files' strings)

- Valve's `steamclient.dll` (Steamworks SDK Redist, app 1007, which fumarole already installs) holds the channel the game
  asks on: `STEAM_DRM_IPC`, `.STEAMSTART`, `STEAM_START_ACK_EVENT_`. So a small host for that library may be enough, with
  neither `steam.exe` nor `steamwebhelper`. Linux's `steamclient.so` has no such names.
- It has `SetLoginToken` and `CLIENTENGINE_INTERFACE_VERSION005`, a way in for a kept sign-in. Not tried.
- It also fetches the buyer's own build of the program ("Requesting server side CEG wrap"). An install by fumarole has
  the program as the depot ships it, so the client has to do that step first; Steam's own install has it done.

## Valve's own stand-in (2026-12-25)

NotProton (GPL-3.0; enables Steam Play inside macOS's Steam by patching it, needs CrossOver) was looked at as evidence
only. It carries a port of Proton's `steam_helper`, and that one is Valve's, BSD-3-Clause: a small `steam.exe` whose
`steam_drm_thread` answers these games' question. It only says that Steam is there; no proof of ownership passes. So the
first attempt is the same handshake in fumarole's launcher, for an account that owns the game, and Valve's `steamclient.dll`
is hosted only if that is not enough. What Steam does beyond it is to deliver the program customised for the buyer.

Tried the same day in fumarole's launcher (not landed): the handshake works and the game takes it, but it was only a 30 s
wait, not why the game ends. After the sign-in the program hashes the file index of `C:\windows` and ends itself. Steam
customises the program for one prefix's `windows` folder (inferred, being checked), so it runs in no other. Imitating the
index or changing the program is out. Next: Valve's `steamclient.dll` in a small host asks Steam for a program made for
fumarole's prefix; its `CClientDRMDownloadJob` has the request and the merge. Each prefix then needs its own copy, apart
from Steam's install.

## Prototype (2026-12-25, fumarole `scratch/steam-host`, not landed)

- Proven: the installed program accepts only the `windows` folder (its file index) of Steam's own prefix for the game.
- Valve's unmodified `steamclient.dll` with the `SteamService.dll` of the same version, in a small host under Wine, signed in
  with the kept sign-in and had Steam make a program for another prefix (`RequestCustomBinaries`, about 61 s). No
  `steam.exe`, no web pages. The host took 117 to 141 MB while at it and is not needed while the game runs.
- Without an account the new program passes the check and stops at its own "no privileges" box; the installed one ends after
  4 s. The signed-in start is the open proof.
- Needs: Valve's matching client files (71 MB) from Valve's public packages, on each machine; an app manifest naming the program under
  `checkguid`; a new request when the prefix is made again. The made program is kept apart from Steam's install.
- To tell the player before this ships: the module Steam sends looks at `C:\\windows`, the drives, `system32` and Steam's folder
  inside the prefix, as Steam does for these games everywhere, and sends about 22 KB back.
- Never call `InvalidateCredentials`, `DestroyCachedCredentials` or `SetLoginInformation`: they end the sign-in at Steam.

Signed in, the made program opened the game's own Setup window and read its licence and achievements (Fedora, 2026-12-25,
03:25). Next: the product version in fumarole; then openSU asks the player once before the first such start and shows the
wait; then the tablet.

## The product version (2026-12-25)

fumarole makes the program at the launch (its `docs/launch.md`, "Programs Steam makes"): 13.8 MB of Valve's files once,
about 40 s a game, no Steam process while the game runs. On Fedora Lara Croft got to its publisher screen with it and
then ended by itself; whether that was the test's key press is being checked.

openSU's side, built and tested against a stand-in launcher:

- `LaunchSpec::consent`: when `fumarole launch` exits with 78 the player is asked once, on openSU's own dialog, and the launch
  runs again with `--make-program`. fumarole keeps the answer. On the PC the question was missing for games Steam
  lists with no system (Lara Croft, Zuma's Revenge): that means Windows, and openSU took it for unknown (2026-12-25).
- `LaunchSpec::steps`: the launcher is given a file (`FUMAROLE_LAUNCH_STEPS`) for its steps, which show as the launch's
  progress and keep the start's time limit from running. On Android `WindowsGameActivity` shows them, as openSU is behind it.
- 76 tells that the program was not made.
- A Windows game is watched by its install folder's name, as a made program runs from a folder of that name elsewhere.

Lara Croft then reached its title and level list with no key pressed (fumarole's issue has why it had ended: checks of the
Steam folder the program was made with, which fumarole now keeps, empty, in the prefix). With that fix it loaded
Spider Tomb, one of the two levels with such a check, ran two minutes and quit with status 0. The making took 44 s, the title came
76 s after the start; later starts take at most 45 s. Of the other marked games none is tried yet.

Started from a hidden openSU on Fedora (2026-12-25, fumarole e3aa195, GE-Proton11-19 through umu-run, a copy of the fumarole
data): the question came, the answer started the launch again, the steps showed, Steam made the program in 49 s and the
game showed its own Rendering Setup window, 98 s after the first start. Two faults in the way were fumarole's (its issues
38, 39): the sign-in could not reach the program maker under umu-run, and packages carried an old one.

On the MatePad (openSU 0.7.2-876) it installed from Fedora over the network, 3.2 GB in two minutes, and Play brings the
question; Cancel ends the start cleanly.

After the player's yes there (2026-12-25) the program was made in 78 s under FEX, and Lara Croft and the Guardian of
Light runs: its movies and its menu at a steady 60 fps, once wine-android's 0027 (white movies) was fixed.

Left: a level played on the tablet, and a Wine for Android release that carries that fix.
