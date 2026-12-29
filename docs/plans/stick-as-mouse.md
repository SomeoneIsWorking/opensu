---
id: 400
title: The left stick as the mouse, for mouse games and setup windows
status: in-progress
created: 2026-12-22
updated: 2026-12-29
---

# The left stick as the mouse, for mouse games and setup windows

Asked for 2026-12-22 (Fedora): a game made for the mouse, such as Bloons TD 6, cannot be played with a pad, since no
stick can be mapped to the mouse. The same is wanted in setup windows like Flashback's "Flashback Configuration": the
left stick moves the pointer and R1 clicks.

## Progress

Written 2026-12-22:

- A stick as the mouse, with a speed, and a button as a mouse button (`input::StickMouse`, `input::MouseButton`): kept
  in `mappings.json`, layered like any output, picked on the mapping card (a stick from L3's or R3's panel, a click from
  the picker's Mouse tab) and played by `app::PadMouse`, which the gyro mouse now goes through as well. Remote play
  carries both.

- The preset (`input::mouseGamePreset`), kept from the mapping card's strip, and Mouse mode (`app::MouseMode`), a row of
  Settings › Controls and of the default Quick settings (Device), which puts the preset over the mapping of the game
  being played, or takes the mouse out of it, until that game ends. A Quick settings layout the player already changed
  gets the row through its Customize.
- Setup windows of known games (`assets/setup-windows.json`, `library::SetupWindows`): while a listed window has the
  stage's focus its game is in mouse mode (`app::SetupWindowFollow`), and that ends as another window takes the focus.
  Off by hand wins. Flashback is listed by its window's title alone: its GOG id is not recorded in this repository, so
  "Flashback Configuration" counts in any game until the id is added under `"ids": {"gog": ...}`. Binary Domain's
  configuration tool, which takes no keys, is listed since 2026-12-29 (606).

Not started: whether an online source records setup windows, and the guess for a game not listed, which waits for the
measurements below.

To check in a game on the stage: the stage's picture holds no cursor, so the shell draws an arrow where the stick
points while the game shows its cursor. A game that hides its cursor gets motion alone.

## Design

- A stick's output in the mapping can be the mouse, with a speed, moved through the path the gyro mouse uses.
- A button's output can be a mouse button: left, right or middle.
- A preset for mouse games: the left stick moves the mouse, R1 clicks, L1 right-clicks.
- In a setup window the preset applies by itself and ends when the game's own window takes its place.
- A quick setting turns the mouse mode on or off by hand, for when openSU guesses wrong.

## Telling a setup window from a game

Asked for the same day: a dependable way to tell, from a list of known games, a wiki or another online source.

First, a manifest openSU ships and can add to: a game's store ids and its setup window's title or program. A listed game
needs no guess. To check: whether an online source (PCGamingWiki, the umu database) records setup windows in a form
openSU could read, and under what licence.

For a game not listed, the window's own signs. No one of them is enough; they are to be measured together on several
real setup windows and small fixed-size games before anything relies on them:

- the window is small, and its size hints lock it (Flashback's: 464 by 406 as both minimum and maximum);
- it has no 3D swapchain: a dialog is painted by the toolkit, and Gamescope's WSI layer reports a game's swapchain
  (an OpenGL game under Wine has none either, so this cannot stand alone);
- it stops drawing after its first picture;
- its title says so ("Configuration", "Setup", "Settings", "Launcher"), which holds in English only.

Seen 2026-12-22 on Fedora (0.7.2-465): Flashback's configuration window is recognised by its title and mouse mode
turns on, at every start. Left: the stick moving the pointer and clicking Play, with a real pad.

Seen 2026-12-23 on Fedora, in Hello Neighbor on a hidden run's stage: R1 mapped to Left click holds the X server's button 1
over the game's window for as long as the pad button is held, press after press.

Shown 2026-12-25 in a hidden run with a kernel test pad: with the preset, the left stick moves an SDL game's pointer, R1
is its button 1 and L1 its button 3.
