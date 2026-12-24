---
id: 490
title: The game stage keeps the size openSU started with
status: investigating
symptom: with a TV connected after openSU started, games draw at the handheld's size and the TV shows them enlarged
state_items: [S057]
tags: [gamescope, display, ally]
created: 2026-12-23
updated: 2026-12-24
---

Seen on the ROG Ally on 2026-12-23: the TV was at 3840 x 2160 while the stage stayed at 1920 x 1080 at 120 Hz.

## Cause

Two owners took the size once, when openSU started:

- `src/session/game_stage.cpp` gives the stage's Gamescope its size on the command line, and
  `src/app/shell_app.cpp` `run` told `GamePresentation` the screen once. Nothing told either of a later one.
- In openSU's own session the outer Gamescope moves its output to the TV but leaves its X11 screen at the size it started
  with (`steamcompmgr.cpp`, with one Xwayland), so openSU's window stayed 1920 x 1080 too and never heard of the TV.

## Fix

- `GamePresentation` is the one owner of the stage's output and of the screen games see. The loop tells it the screen
  openSU's window is on (`setScreen`), and a change goes to the stage as the fork's root property
  `GAMESCOPE_OUTPUT_MODE` (width, height, Hz). It is a property and not a console command because it goes over the
  connection that carries `GAMESCOPE_XWAYLAND_MODE_CONTROL`: the output, which bounds the games' screen, arrives first,
  and both are set again on a stage that restarted.
- The outer Gamescope is started with the fork's `--screen-follows-output`, so openSU's window takes the TV's size and
  SDL its rate.

## What a running game sees

Nothing. Its X11 screen, its windows and their size stay as they were, and Gamescope fits its picture into the new
output with the game's own upscaling filter: a 1920 x 1080 game is enlarged on a 4K TV, and a 4K game is shrunk on the
handheld's panel when the TV goes. Telling it would send it a RandR change, and Gamescope would resize its fullscreen
window with it: some games take that well, others remake their renderer wrongly, keep drawing the old size into a corner
or close, and one that reads its resolution only at start gains nothing. Only the pace changes for it, as Gamescope hands
out frames at the new rate.

The next game, and the X11 screen as soon as no game runs, get the new size and rate. A game's own resolution setting is
a share of the screen it is started on.

A game already running when another starts beside it shares the stage's one X11 screen with it, so it does see that one's
size, as before with per-game resolutions.

## Remote play

While a guest is shown the running game, the stage's output and the game's screen are left alone whatever the host's
screen does; the host's screen reaches the stage when the guest's game ends or the player is back at the host. A guest's
screen larger than the stage is still fitted into it.

## Checked

On Fedora, everything headless and silent, 2026-12-24:

- An X11 client in the fork's Gamescope started at 1920 x 1080 at 120 Hz, its output set to 3840 x 2160 at 60, 1280 x 800
  at 90 and back to 4K: Gamescope's screenshots had the output's size with all four corners of the client's picture, its
  refresh feedback followed, and the client got no resize and no RandR event. An invalid mode was refused with an error.
- openSU, hidden, in a headless outer Gamescope started with `--screen-follows-output`, whose output became a 4K one and
  went back: openSU's window and the stage's output followed, the game already running kept its size and its whole picture
  both ways, and the next one started at 3840 x 2160 at 60 Hz. With no game left the stage's X11 screen was 1920 x 1080
  at 120 Hz again.
- The first of those runs ended in a lost GPU device, which was issue 519, fixed with this.

Left: a real TV on the Ally in openSU's own session.
