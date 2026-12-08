---
id: 231
title: Games see only the virtual pads
status: in-progress
created: 2026-12-06
---

# Games see only the virtual pads

The player, 2026-12-06 (Fedora desktop), on hearing that a game started outside Painted Wall on the
ROG Ally reads InputPlumber's pad directly, so Vibration strength cannot reach it there:

- "IMO games should only see the virtual pad"
- "Well if we make the Distro then I don't plan on installing Steam or InputPlumber there anyway"
- "I mean unless you think InputPlumber is worth using there too"
- "these sound fine, I don't care much about what Steam sees btw" (2026-12-06, Fedora desktop), on
  the proposal: no InputPlumber in the distro, Painted Wall reading the Ally's back buttons, side
  buttons and gyro itself, and every window outside Painted Wall getting the virtual pads, the
  desktop's Steam included
- "I'm more favored towards using fumarole for Steam everywhere" (2026-12-06, Fedora desktop): Steam
  games run through fumarole, launched by Painted Wall, rather than through the Steam client

## Design

- Whenever Painted Wall runs, every game reads Painted Wall's virtual pads and never a real pad:
  the games it launches (as now) and any other program with the focus. The real pads are Painted
  Wall's alone: grabbed, so their evdev and joystick nodes carry nothing to anyone else.
- The shell in front reads the real pads and the virtual pads rest; another window in front gets
  the virtual pads live, with no game mapping; a game Painted Wall launched gets them with its
  mapping, as now. The virtual pads stay while focus moves, so no program sees a pad come and go.
- Everything that passes through the virtual pads (Vibration strength, the motors, the mappings,
  chords, gyro through the DualShock 4) then holds for every game, wherever it was started.
- In the distro ([ideas](../ideas.md)) there is no Steam and no InputPlumber: Painted Wall is the
  one owner of the handheld's controller and reads its own pad nodes itself, the ROG Ally's back
  buttons (M1, M2) and the two beside the screen from the device InputPlumber maps them from
  (`ally_type1.yaml`), and its motion sensor (IIO), given to games through the virtual DualShock 4.
- What the desktop's Steam sees does not matter: it gets the virtual pads like any other program.
  Steam games run through fumarole everywhere, so they are games Painted Wall launches and read
  their virtual pads with their mapping.

## Open

- Guide pressed while another desktop window is in front reaches only the shell, whose window
  is behind; it does not yet bring the shell's window forward.
- Inside Painted Wall's own Gamescope session, with no Steam of its own to guard, the pads are
  still left free between games (`PadOwner::claimFor`); the desktop's hold is not applied there.
- A grab does not hide a pad's hidraw node, which SDL's HIDAPI drivers and Steam read directly
  (Sony and Nintendo pads); hiding those takes a node permission only root sets (a udev rule from
  the root helper, or the distro's own rules).
- A game Painted Wall launched keeps reading its virtual pads while another window is in front, so
  that window needs virtual pads of its own the game is told to ignore, or the game reacts too.

## State

- Games Painted Wall launches already see only the virtual pads (`gamepad::PadSource::hold`, SDL
  told to ignore every other controller).
- As a window on a desktop (KDE Plasma; `ShellSession::hidesWindow`) the pads are always grabbed
  and the desktop's windows get the virtual pads (`app::PadOwner::serveDesktop`). The focus is the
  desktop's keyboard focus on the shell's window as SDL reports it (`ShellWindow::hasFocus`,
  `SDL_WINDOW_INPUT_FOCUS`, set by KWin's keyboard enter and leave on Wayland or FocusIn and
  FocusOut on X11), so no KWin script or D-Bus is needed. With no game held and Steam not lent
  them, the pads are held for the desktop with no mapping: the shell's window focused reads them
  and the virtual pads rest; another window focused (the window hidden to the tray included) gets
  them live and the shell hears only Guide; the same virtual pads stay across every focus change. A
  launch drops that hold for the game's (the virtual pads made again with its mapping) and its end
  takes it up again; the game's own path is as before. On each switch the shell is released every
  button it heard held and the virtual pads rest (every key up). Inside Painted Wall's own
  Gamescope session nothing changes. Tested: `focus_owner` (focus in, focus out, no held button
  left on a switch, a launch and its end). Not yet shown on the desktop with a real pad: with
  Painted Wall on the KDE desktop, at Home, `evtest` on the real pad's node reports it grabbed and
  the virtual pad (`opensu virtual pad`, or `opensu virtual DualShock 4`) shows; focus a desktop program
  that reads pads (`sdl3 testcontroller`, Steam): it moves with the real pad while Painted Wall's
  Home does not; click Painted Wall's window: Home moves again and the program sees a resting pad,
  no button stuck on either side.
