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
- `WindowsGameActivity`, its task and `EdgeButtons` go once this holds.

## To be shown

On the phone, then the tablet: Zuma's Revenge, LIMBO and Hades' menu start, play by touch and pad and close; the
Guide menu opens over the game; Home and back ten times; a game made to crash leaves openSU running. Frame times, input delay
and memory are no worse than on the game's own screen, measured on the same scene both ways before the old way is removed.

Progress: none.
