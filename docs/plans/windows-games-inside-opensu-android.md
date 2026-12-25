---
id: 556
title: Windows games run inside openSU on Android, not on a screen of their own
status: in-progress
created: 2026-12-25
---

# Windows games run inside openSU on Android, not on a screen of their own

Decided by the player on 2026-12-25 (device not stated), on hearing that a Windows game has its own Android screen and that
openSU's interface therefore cannot simply lie over it: make the games run in openSU, not in a window of their own.

## Now

A Windows game is shown in the shell's one Activity: `WindowsGameService` runs Wine's `WineDesktop` in the `:windows` process
and hands its views over as one `SurfacePackage` (`SurfaceControlViewHost`), which `WindowsHost` shows in a `SurfaceView` under
the shell's. `GameInput` decides which touches, keys and pads are the game's. The shell's layer is hidden while it shows
nothing (`display::OverlayMode`), its loop then passes four times a second and its sound device is closed. The loading page ends
at the first picture a program draws (`WineDesktop.picture_changed`). It needs Wine for Android 11.22-6; older ones are not
used.

## To build

- One Activity, the shell's. The game's picture is a `SurfaceView` under the shell's, which is clear where nothing is
  drawn, as `EmbeddedRunner` does for the built-in emulators.
- Wine stays in its `:windows` process, so a game that crashes does not take openSU with it. It runs there as a bound
  service.
- Wine's Android driver draws its windows as a tree of views (`WineActivity.java`: `TopView`, `WineView`, `ClientView`). First
  candidate: `SurfaceControlViewHost`, which lets the service keep that tree and hand it to the shell as one surface.
  `WineActivity` is split so that what it shows does not need an Activity. If a game's Vulkan surface does not work or
  costs more inside it, the shell hands Wine a plain surface instead.
- Touches, mouse, pads and keys arrive at the shell, which keeps what is meant for its own interface and passes the rest
  on. A touch beside a menu or keyboard reaches the game.
- The Guide menu, file picker, edge buttons, loading page and keyboard (555) are the shell's own drawing, once.
- When the shell shows nothing its layer is hidden, so the game's frames go to the screen as directly as today.
- Home and back, the screen going off, turning the device and a call leave the game as it was.
- Nothing of Wine's own is ever seen (asked 2026-12-25): no desktop, taskbar, Start button, wallpaper, helper window or
  Wine message while a game starts, between its windows or as it ends. openSU's loading page stays until the game itself
  has drawn a picture, which is later than its first window (528 ends the page there), and comes back if the game has
  no window for a while, as between a launcher and its game.
  A window that needs the player (a launcher, a licence, an error, a setup) is shown, over openSU's own background.
  A game that draws nothing for long gets the page's Close and what its log last said, not an empty screen.
- No Windows desktop as a place: the game's windows lie on openSU's surface one by one, scaled to it, over black. Explorer's
  desktop window is not started where a game runs without it. Programs still ask Windows for a desktop's size and
  handle, and Wine goes on answering that; it is only never drawn. A minimised full-screen game is
  brought back, there being no taskbar to do it (wine-android 0029).
- `WindowsGameActivity`, its task and `EdgeButtons` go once this holds.

## To be shown

On the phone, then the tablet: Zuma's Revenge, LIMBO and Hades' menu start, play by touch and pad and close; the
Guide menu opens over the game; from Play to the end a film shows no picture but openSU's and the game's; Home and back ten times; a game made to crash leaves openSU running. Frame times, input delay
and memory are no worse than on the game's own screen, measured on the same scene both ways before the old way is removed.

Seen on the phone (HONOR 600) on 2026-12-26 with Zuma's Revenge, up to its menu: a film from Play shows openSU's page, then
the game; the Guide menu opens over the running game and Back closes it; touches beside the keyboard (555) reach the game;
Home and back six times and the screen going off left the same processes and picture, and with the screen off they use no
CPU; the game's process ended by force left openSU running, which told that the game was over. The title: 1815 frames in
30 s, one late, none dropped.

Left: CPU, memory and input delay against the old way in one run, what the screen shows after a crash and after the screen
was off, a pad, LIMBO and Hades' menu, then the tablet.
