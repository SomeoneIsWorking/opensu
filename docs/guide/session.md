# Gamescope: the game stage and the login session

On Linux openSU runs games inside its own pinned
[Gamescope fork](https://github.com/SomeoneIsWorking/gamescope) ([building.md](building.md#the-gamescope-fork)).
Qt programs in it run through Xwayland (`QT_QPA_PLATFORM=xcb;wayland`; Wayland only for one built without
X11), where fullscreen has no title bar and a GL child window is part of its window.

Started from a desktop, openSU is a fullscreen window there, drawn by the desktop like any
other (its cursor, its scaling). Steam and games run on a headless Gamescope of openSU's own,
the stage, whose picture openSU draws in its window. Alt+F4 over a game closes the game; at
rest, on a device that hosts games, it puts the window away. From Launch until the game is over everything stays in
openSU's window: a launcher or splash, and any gap while a game swaps one window for another,
shows openSU's own screen, never the desktop. With `--session`
openSU is the login session itself. Windows, macOS and Android have no Gamescope; there openSU is a
launcher ([install.md](install.md#what-each-platform-gets)).

## Resolution, upscaling and frame generation

Inside openSU's Gamescope every game has, in its setting layers ([libretro.md](libretro.md#setting-layers)):

- **Resolution and upscaling**: Resolution (Full, or 5/6, 3/4, 2/3, 1/2 of the screen, keeping its
  shape), Upscaling (Linear, AMD FSR, NVIDIA Image Scaling, Nearest, Integer) and Sharpness for FSR
  and NIS. The game draws at that size and Gamescope upscales it to the screen.
- **Frame generation**, off by default: adaptive to the screen's refresh rate with up to 2x, 3x or 4x the game's
  frames, or Custom, fixed ratios or adaptive to a target frame rate. It runs the frame-generation shaders of your own
  Lossless Scaling from Steam (its `Lossless.dll`, read in place), on the game in front.

Outside openSU's Gamescope, Lossless Scaling's frame generation runs only for games the built-in
runner plays: the runner scales the core's frames up four times, pixel for pixel, before the
shaders, so pixel art stays sharp. Resolution and upscaling still apply only in openSU's Gamescope
session.

## The login session

`--session` makes openSU the login session: from a display manager it starts the pinned Gamescope
top level on the seat (`--backend drm`, the monitor's own mode) with openSU in it, and there is no
desktop underneath. Closing openSU ends the session.

From the desktop, open the Guide menu, then Power. **Install session mode** explains what it is and
what it installs, and on Install openSU asks for the administrator's authentication in its own
card (polkit asks openSU's own agent for what openSU starts): whatever the system's PAM stack uses,
a password typed on the pad's keyboard or a keyboard, or a fingerprint, face or phone, whose
messages the card shows while it waits, with Cancel. openSU, wherever it runs from (an install, the AppImage, a build tree), puts the
files together in its runtime folder and runs one root step through polkit:

```sh
pkexec /bin/sh $XDG_RUNTIME_DIR/opensu/session-install/install-session.sh
```

which puts four things in place:

| File | Why |
| --- | --- |
| `/usr/local/share/wayland-sessions/opensu.desktop` | the session entry the display manager (SDDM, plasmalogin) lists |
| `/usr/local/share/applications/opensu-switch-to-session.desktop` | **Switch to Gaming Mode** in the desktop's menu (System; searching "Gaming" finds it; icon `opensu-gaming-mode`, installed beside openSU's own): `opensu --switch-to-session`, the same switch as Power's |
| `/usr/local/libexec/opensu-session-select` | a small root-owned script that sets which session the next login uses (`opensu` or `restore`) |
| `/etc/sudoers.d/zz-opensu-session-select` | lets your user run exactly that script with exactly those two arguments, without a password |

Afterwards Power shows **Switch to session mode** (press A twice): it selects openSU for the next
login and logs the Plasma session out, and the display manager logs in to openSU. Switch to Gaming
Mode in the desktop's menu does the same without openSU open. A switch entry an older openSU
wrote under another name is not the installed one, so Power offers Install session mode again to
replace it. With autologin the choice stays: every
boot signs in to the session switched to last, openSU or the desktop. In the session, Power then
**Switch to desktop** selects the previous session again and ends openSU. With SDDM autologin the
selector writes `/etc/sddm.conf.d/zz-opensu-session.conf` (`[Autologin] Session=`, which wins over
`kde_settings.conf`) and removes it on restore; without autologin it sets SDDM's last session in
`/var/lib/sddm/state.conf`. Where `display-manager.service` is plasmalogin (opensu-os), the
selector writes the same drop-in to `/etc/plasmalogin.conf.d/zz-opensu-session.conf`, and restore
empties it rather than removing it: plasmalogin lists its drop-ins once, when it starts, so a
drop-in made later is not read until the next boot. Installing session mode places it empty. Without
plasmalogin autologin the selector refuses, and openSU is picked at the login screen. What was there before is
kept in `/var/lib/opensu/previous-session`.
Switching to session mode ends the session with KDE's `org.kde.Shutdown.logout`, so it needs
Plasma; on another desktop the selection is undone and the refusal shown.

The session entry names what started openSU: the AppImage file (not its mount, which changes on
every run), the installed `opensu` or a build tree's. Without the selector, Switch to desktop in a session entered through an
entry installed by hand still works: openSU leaves a note, ends its Gamescope and starts
`startplasma-wayland` in the session's place.

### When a game asks for a file or folder

In the login session openSU shows its own file chooser over the game, for programs that ask the desktop portal (SDL3
games, GTK and Qt programs openSU starts). It works with a controller: A picks, Left goes up a level, Start takes the
choice, B cancels. It needs `xdg-desktop-portal`, which Plasma brings. On a desktop the games openSU starts get the same
chooser, and every other program keeps the desktop's own dialog.
What is not covered yet is in the
[plan](../plans/file-and-folder-requests-from-games.md).
