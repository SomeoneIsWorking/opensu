# Gamescope: the game stage and the login session

On Linux Painted Wall runs games inside its own pinned
[Gamescope fork](https://github.com/SomeoneIsWorking/gamescope) ([building.md](building.md#the-gamescope-fork)).
Qt programs in it run through Xwayland (`QT_QPA_PLATFORM=xcb`): Gamescope shows a Wayland window's
own surface only, so a Qt emulator's picture would stay blank.

Started from a desktop, Painted Wall is a fullscreen window there, drawn by the desktop like any
other (its cursor, its scaling). Steam and games run on a headless Gamescope of Painted Wall's own,
the stage, whose picture Painted Wall draws in its window. Alt+F4 over a game closes the game; at
rest, with the tray, it puts the window away. From Launch until the game is over everything stays in
Painted Wall's window: a launcher or splash, and any gap while a game swaps one window for another,
shows Painted Wall's own screen, never the desktop. With `--session`
Painted Wall is the login session itself. Windows, macOS and Android have no Gamescope; there Painted Wall is a
launcher ([install.md](install.md#what-each-platform-gets)).

## Resolution, upscaling and frame generation

Inside Painted Wall's Gamescope every game has, in its setting layers ([libretro.md](libretro.md#setting-layers)):

- **Resolution and upscaling**: Resolution (Full, or 5/6, 3/4, 2/3, 1/2 of the screen, keeping its
  shape), Upscaling (Linear, AMD FSR, NVIDIA Image Scaling, Nearest, Integer) and Sharpness for FSR
  and NIS. The game draws at that size and Gamescope upscales it to the screen.
- **Frame generation**, off by default: a preset (Off, Smooth 60, Match display) or Custom, fixed
  ratios or adaptive to a target frame rate. It runs the frame-generation shaders of your own
  Lossless Scaling from Steam (its `Lossless.dll`, read in place), on the game in front.

Outside Painted Wall's Gamescope, Lossless Scaling's frame generation runs only for games the built-in
runner plays: the runner scales the core's frames up four times, pixel for pixel, before the
shaders, so pixel art stays sharp. Resolution and upscaling still apply only in Painted Wall's Gamescope
session.

## The login session

`--session` makes Painted Wall the login session: from a display manager it starts the pinned Gamescope
top level on the seat (`--backend drm`, the monitor's own mode) with Painted Wall in it, and there is no
desktop underneath. Closing Painted Wall ends the session.

From the desktop, open the Guide menu, then Power. **Install session mode** explains what it is and
what it installs, and on Install Painted Wall asks for the administrator's authentication in its own
card (polkit asks Painted Wall's own agent for what Painted Wall starts): whatever the system's PAM stack uses,
a password typed on the pad's keyboard or a keyboard, or a fingerprint, face or phone, whose
messages the card shows while it waits, with Cancel. Painted Wall, wherever it runs from (an install, the AppImage, a build tree), puts the
files together in its runtime folder and runs one root step through polkit:

```sh
pkexec /bin/sh $XDG_RUNTIME_DIR/paintedwall/session-install/install-session.sh
```

which puts three things in place:

| File | Why |
| --- | --- |
| `/usr/local/share/wayland-sessions/paintedwall.desktop` | the session entry SDDM lists |
| `/usr/local/libexec/paintedwall-session-select` | a small root-owned script that sets which session the next login uses (`paintedwall` or `restore`) |
| `/etc/sudoers.d/zz-paintedwall-session-select` | lets your user run exactly that script with exactly those two arguments, without a password |

Afterwards Power shows **Switch to session mode** (press A twice): it selects Painted Wall for the next
login and logs the Plasma session out, and SDDM logs in to Painted Wall. In the session, Power then
**Switch to desktop** selects the previous session again and ends Painted Wall. With SDDM autologin the
selector writes `/etc/sddm.conf.d/zz-paintedwall-session.conf` (`[Autologin] Session=`, which wins over
`kde_settings.conf`) and removes it on restore; without autologin it sets SDDM's last session in
`/var/lib/sddm/state.conf`. What was there before is kept in `/var/lib/paintedwall/previous-session`.
Switching to session mode ends the session with KDE's `org.kde.Shutdown.logout`, so it needs
Plasma; on another desktop the selection is undone and the refusal shown.

The session entry names what started Painted Wall: the AppImage file (not its mount, which changes on
every run), the installed `paintedwall` or a build tree's. Without the selector, Switch to desktop in a session entered through an
entry installed by hand still works: Painted Wall leaves a note, ends its Gamescope and starts
`startplasma-wayland` in the session's place.
