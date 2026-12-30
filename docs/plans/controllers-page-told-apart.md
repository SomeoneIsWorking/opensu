---
id: 653
title: A Controllers page where each pad is told apart and has its own options
status: in-progress
state_items: S003
created: 2026-12-30
updated: 2026-12-30
---

# A Controllers page where each pad is told apart and has its own options

Asked 2026-12-30 (Ally): on Settings › Devices › Controllers it is not clear which device is which, and
the rows of every pad are stacked on one another.

## Design

- One row per pad, in player order: its player number, its name, how it is connected and its battery.
  Two pads of one make are told apart by the number and by pressing: the row of the pad being pressed
  lights up.
- A row opens the pad's own page: its player number and how to change it, Calibrate, Calibrate motion,
  the Joy-Con rows, Disconnect.
- Vibration strength for each controller (asked 2026-12-30), kept with the pad across reconnects, on
  its own page; the strength set for a game still applies on top of it.
- Each controller is a card with a drawing that looks like the real one: Xbox, PlayStation, Switch Pro and the ROG
  Ally, drawn after the device (user, 2026-12-30, of the first mockup).
- Identify vibrates one controller, so that it is found in the hand (user, 2026-12-30).
- A controller can be given a colour, which its card and drawing take. It stays with that very controller by its device
  ID, so that several Xbox controllers are told apart for good (user, 2026-12-30).
- The colour is on the screen only: no controller's or handheld's lights are changed for it (user, 2026-12-30).
- The rows about every pad (chords, the Guide button, Wii Remotes) stand apart from the list.

## Progress

- 2026-12-30: written. `DevicesController::controllersPage` lists one row per pad (`controller:<id>`), `padPage` is the
  pad's own page; the strength is `Settings::padVibration` by `calibrationKey`, applied in `EvdevPads::strengthOf`.
  Left: seen on a screen with two controllers, and felt on a real one.
- 2026-12-30: seen in pictures: still a plain list. The rows have one icon, and a press changes only the small text at a
  row's right, not the row. Mockups sent to the user: a card for each controller with its drawing, player number in a
  colour of its own, battery, and the whole card lit while one of its buttons is pressed; the controller's own page with the same card
  beside its options; the rows about every controller on a page of their own. Built once the user has seen them.
- 2026-12-30: built: `ui::PadCard` with the drawings of `assets/controllers`, side by side on Controllers and beside the
  options on the controller's own page; Identify there and on X; the colour is `Settings::padColours` by
  `calibrationKey`; the rows about every controller are the page Buttons and shortcuts (`devicesButtonsPage`), and Quick
  settings pins of moved rows follow. Left: the user's look with real controllers. Two controllers that
  report no device ID share one colour and vibration strength.
