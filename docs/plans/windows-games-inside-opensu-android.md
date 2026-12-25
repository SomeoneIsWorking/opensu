---
id: 556
title: Windows games run inside openSU on Android, not on a screen of their own
status: planned
created: 2026-12-25
---

# Windows games run inside openSU on Android, not on a screen of their own

Decided by the player on 2026-12-25 (device not stated), on hearing that a Windows game has its own Android screen and that
openSU's interface therefore cannot simply lie over it: make the games run in openSU, not in a window of their own.

## Now

`WindowsGameActivity` (Wine's `WineActivity`) is an Activity of its own task in the `:windows` process. The shell comes
over it as a second, translucent Activity, and while it does the game is paused and gets no input. Coming back to
a game, the screen's turn and the Guide menu all go through moving tasks about, which 547 is a defect of.
The buttons of the left swipe are drawn a second time, in Java (`EdgeButtons`).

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

Progress: none.
