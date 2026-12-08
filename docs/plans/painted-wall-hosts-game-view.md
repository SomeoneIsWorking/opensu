---
id: 182
title: Painted Wall hosts the game's view
status: done
created: 2026-12-03
---

# Painted Wall hosts the game's view

Asked 2026-12-03 (ROG Ally), answering "game's window closing and Painted Wall's window taking focus
back" (`issues/window-switch-on-game-exit.md`): "I was hoping for something like Painted Wall hosting
the game window inside it so Painted Wall is always at the top of the window hierarchy without
switching. We can make Painted Wall host a gamescope view inside it instead of gamescope hosting
Painted Wall"

## Status

Chosen 2026-12-03 (ROG Ally) over drawing Home before the game's window goes: build the design
with Painted Wall hosting the Gamescope view "try this". Built: since step 6 every game inside
Gamescope runs on the stage.

- Step 1 built 2026-12-03 (`session::GameStage`, `--stage-keeper`, the Appearance toggle). With the
  toggle on, the stage reports its sockets about 0.2 s after it starts (Fedora 3840x2160 at 60 Hz,
  the Ally 1920x1080 at 120 Hz: `DISPLAY=:3 WAYLAND_DISPLAY=gamescope-1
  LIBEI_SOCKET=gamescope-1-ei`); a SIGSEGV to its Gamescope restarts it, and switching off leaves
  no scope or report behind.
- Step 2 built 2026-12-03. Hosting is read at start, since Steam and the display owners bind to one
  display: the session opens the stage before anything else and hands out its `GameDisplay`, which
  the handoff's launches, Steam (and its sandbox), the handoff's window watch, Steam's window
  hiding, presentation atoms, typing and remote play's capture and input take; focus, the night
  light and the nested window stay on the shell's own Gamescope. On Fedora with it on: Steam starts
  on `DISPLAY=:3`/`gamescope-1` and its windows are hidden there; Ben 10 (PCSX2) launches with the
  stage's display, its window is the stage's focused one, the handoff sees it show and Close game
  ends it. The shell meanwhile shows its empty backdrop: the picture is step 3.
- Step 3 built 2026-12-03. `stream::ScreenCapture` gains a DMA-BUF mode: Gamescope hands out its
  linear NV12 buffers (modifier 0, one plane, chroma after the luma rows), each going back to it
  through a loop event once the GPU is done with it; `app::HostedPicture` draws the newest into
  RGBA with `gpu2d::DmabufPicture` and the shell draws it under its UI while a game is in front
  (`ShellApp::stagePicture`), the capture open only while a game runs. On Fedora Ben 10's memory
  card screen fills Painted Wall's frame at 3840x2160, its blue cross in its colours, and Close game
  goes back to Home with the capture closed.
  On the Ally Tomba! (PSX CHD in RetroArch) shows in Painted Wall's window on the real screen and
  in its own frame, the GPU sampling the buffers; this needs the SDL fork, which the AppImage now
  bundles.
- Step 4 built 2026-12-03. Hosted, the overlay is `HostedGameOverlay`: the window stays in front
  and what is over the game is only what the shell draws; the game-time keys are still
  `GameKeys`. `FocusFollow` reads the stage, which counts only while a game runs (at Home the
  shell holds the focus, Big Picture still closed), so `PadOwner` and presentation follow the
  game there. While no menu is up the window's keys and pointer go to the stage
  (`app::HostedInput`, `stream::ScreenInput` shared with remote play's host). On the Ally, Guide
  over Tomba! draws the Guide menu over its picture, F1 pressed in the window loads DuckStation's
  save slot in the game, and Close game shows Home with no switch. A game that hides its cursor
  gets the window's pointer held and its motion (`stream::GameWindow` on the stage). While the pads
  are lent to Steam (the SteamGridDB sign-in, a Steam giveaway's page) the stage has the screen:
  the shell draws only its picture (`Shell::setPictureInFront`), the keys and pointer go there,
  and Guide closes Big Picture (`FocusFollow::bringShellBack`); not yet seen in the product, as
  neither page is opened without the player.
- Step 5 measured 2026-12-03 on the Ally, Tomba! for 30 s from 20 s after launch, two runs each
  way, every line within 0.8% run to run (`tools/process_work.py` on the Gamescopes and the
  shell; the shell's own `[perf] shell loop in game` and `[perf] stage …` lines at the game's end):
  - Gamescope: 0.97 G user instructions shared; hosted 0.43 G (the outer) plus 0.78 G (the stage),
    1.21 G, 25% more.
  - The shell: 0.26 to 0.37 M instructions a pass at p50 hosted against 10.5 M shared, where the
    hidden window still does Home's work (`issues/shell-loop-costs-at-rest.md`).
  - Delay added: a frame is drawn p50 4.6 to 5.0 ms, p99 13.4 ms, max 16.4 ms after PipeWire
    hands it over, then waits for the shell's present and the outer Gamescope.
  - Pacing: about 15% of the stage's frames were never drawn; since `HostedPicture` draws each
    once and in order (`issues/hosted-view-drops-frames.md`), 1 to 2%, a frame drawn p50 3.2 to
    6.1 ms, p99 16 to 23 ms, max 32 ms after the handover.
  - A Steam game: Terraria (Steam, native) launched on the Ally shows its title screen in Painted
    Wall's window, the Guide menu over it, and Close game ends it.
- Step 6 built 2026-12-03: the toggle and `hostedGames` are gone, the session always opens the
  stage (a stage that cannot start fails the start, as the display does), and the shared path's
  overlay (`session::GamescopeOverlay`, `GameScreen::takeFocus`) is removed. The left edge's
  touches, which Gamescope's edge band gave the overlay, are the shell's through `app::EdgeTouch`:
  on the Ally a swipe over Tomba! shows the Guide button and its tap opens the Guide
  (`issues/edge-guide-tap-over-hosted-game.md`).
  Frame generation runs in the stage's Gamescope and its frames reach the picture: Tomba!'s intro
  on the Ally (the player's adaptive setting, target 60) made about 41 real frames a second over a
  12 s window and the stage showed about 57 (`framegen:` lines in `gamescope-stage.log`), while the
  shell received 823 frames in those 12.0 s (68.7 a second, `[perf] stage frames per present`
  between runs closed 20 and 32 s in).

## Asked for

- Painted Wall stays the top window the whole time a game runs; starting, leaving or ending a game
  is no window switch.
- The game's picture is a view inside Painted Wall's window, from a Gamescope that Painted Wall
  hosts, instead of Painted Wall running as a client inside Gamescope as today.

## Design

Today Painted Wall's window is one client of its own Gamescope (nested on a desktop, top level in
the login session) and every game, Steam and emulator is another; Gamescope shows the focused one
and Painted Wall's window rides over it as the overlay (`session/gamescope_overlay`). A game that
ends hands Gamescope's focus back, which is the switch the player sees.

Hosted, games get a Gamescope of their own and Painted Wall's window is the only thing its outer
Gamescope ever shows:

- **The stage.** One headless Gamescope (`--backend headless`, the window's size and the display's
  rate, `--expose-wayland`), started with the shell and kept for its life, holds Steam, the
  emulators, the built-in runner and every game. Its only own child is a keeper
  (`paintedwall --stage-keeper`) that reports the stage's `DISPLAY`, `WAYLAND_DISPLAY`,
  `GAMESCOPE_WAYLAND_DISPLAY` and libei socket and waits; a crash restarts it on the compositor's
  restart budget.
- **Launches.** `launch/child_environment` sets the stage's display variables over every program
  Painted Wall starts, so games, Steam and emulators open there.
- **Game display owners.** What reads or drives "the Gamescope the game is in" takes the stage's
  display: focus and the handoff (`GamescopeWindows`), presentation (resolution, upscaling, frame
  generation atoms), Steam window hiding, typing into the game, remote play's capture and input.
- **The picture.** The stage's PipeWire stream, DMA-BUF NV12 (`StageCapture`, whose one link
  remote play's host shares), imported as one texture (the SDL fork's DMA-BUF plane) and
  drawn under the shell's UI each frame while a game is in front.
- **The overlay.** A Linux `GameOverlay` backend for the hosted view: `enter`, `show` and `leave`
  pick what the shell draws, never a window switch; while the game has the controls the window's
  keys, pointer and wheel go to the stage through XTest on its Xwayland (libei), and the shell
  still sees its own shortcuts. Pads stay the game's own (`PadOwner` from the view, not
  Gamescope's focus).
- **Exit.** A game's end is a frame of the shell's: the frame after it is Home, whose ground is
  opaque, so nothing of the game's last picture shows and nothing switches.

## Steps

1. The stage and its keeper, behind a Settings › Appearance toggle until step 6.
2. Launch environment and the game display owners on the stage.
3. Capture in DMA-BUF and the picture under the shell's UI.
4. The hosted `GameOverlay`: input forwarding, pads, the Guide over the game.
5. Proof on the Ally: launch, Guide, quit from the game's menu and Close game with no switch in
   frames; frame pacing and input delay against the shared Gamescope (`perf-units`).
6. On by default; the shared-Gamescope game path removed.
