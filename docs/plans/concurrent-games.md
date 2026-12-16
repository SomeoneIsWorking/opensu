---
id: 324
title: Run more than one game at a time, Wine games side by side in one prefix
status: done
created: 2026-12-16
---

# Run more than one game at a time

Asked by the player (2026-12-16, Fedora): openSU should become able to run several games at once,
including Wine games sharing the one prefix. Today `src/app/game_launch.*` owns a single launch and
stopping a Wine game runs `wineserver -k` on its prefix, which would end any other game there.
fumarole's side is its plan `docs/plans/concurrent-games-one-prefix.md`.

## Design

- `GameLaunch` holds a set of running launches, each with its own containment (scope, keeper, Job
  Object, process group), and every reader of "the running game" asks for the game in front or a
  game by id instead.
- A Wine prefix gets one owner per prefix: its wineserver and wineboot processes run in a prefix
  scope started before the first game, so a game's scope holds only that game's processes.
  Stopping a game stops its scope; `wineserver -k` runs when the last game in the prefix ends.
- Per-process Steam state (the ActiveProcess key) is answered per game by fumarole, not raced
  through the shared registry.
- Now playing (308) lists every running game here, the Guide's Close and the stage's front game
  follow the chosen one, and hosting stays one game per guest.

- Every game in a prefix, and the session that holds its shared processes, run on the one display
  of the stage: a Wine session cannot span X displays (fumarole found a game on another display
  dying with BadWindow when another starts or stops). The stage is the only Gamescope openSU starts
  for games, and `SharedSessions` gives the session the games' display environment.

## Progress

- Built (2026-12-16): `Handoff::Run` holds each launch's group and force-close; `GameLaunch` runs
  any number of games, the one in front the player's last choice (`/game/front`, Now playing's
  Resume) and closes one by id (`/game/close <id>`, Now playing's Close) or all at quit.
  `StageFront` owns `GAMESCOPECTRL_BASELAYER_WINDOW` (the browser leads, then the chosen game while
  several run); the Gamescope fork honours it outside Steam's mode (fork b3fb6bf0). A game that
  shows beside others ends its launch panel. Openly refused beside other games: a game on
  openSU's own runner (one `RetroSession`), two games on one emulator install's settings, a
  guest's launch, a second game while the one here has guests, and a streamed game; a guest is
  offered the game here only while it runs alone.
- Built: `SharedSessions` holds a place's shared processes in `<session>-shared-N.scope`, on the
  games' display. Plain Wine prefixes use `wineserver -p`, `wineboot` and a `cmd` waiting on a
  silent pipe (without it Wine ends services.exe and explorer.exe between games, and they restart
  in the next game's scope), then `wineserver -k` after the last game; fumarole's Windows games use
  `fumarole prefix start|stop` (fumarole plan 6, fumarole 4175557).
- Shown on Fedora (2026-12-16): Absolute Drift and Snakebird (through Steam) side by side on the
  stage; `/game/front` moved the stage's focus (GAMESCOPE_FOCUSED_WINDOW) to each in turn, and
  closing Snakebird by id left Absolute Drift running and on screen. Zuma Deluxe, Escape Goat and
  Zuma's Revenge through fumarole and umu-run (GE-Proton 11-19) in fumarole's one prefix: its
  wineserver, services and holder in the shared scope, each game's scope holding only that game (a
  second umu-run joins the first's wineserver); closing Escape Goat and then Zuma Deluxe left the
  others running and on screen; the last game out ran `fumarole prefix stop` and the shared scope
  ended.
- Built: Proton games in openSU's own prefixes (Epic and GOG Windows installs, own `.exe` games)
  share a session the same way. umu-run's Windows programs get no stdin, so `cmd` waiting on a
  pipe exits at once there; the holder is `cscript` running `opensu-session.js`, which openSU
  writes into the prefix: it runs `wineboot`, prints a ready line and sleeps. Every umu-run gets
  `PROTON_VERB=run`, as fumarole's do, since Proton's default verb waits for the running
  wineserver to exit and a second game would never start. After the last game the build's own
  `wineserver -k` ends it.
- Shown on Fedora (2026-12-16, `scratch/p324a/`): Nuclear Throne and Minit (Epic, GE-Proton 11-19)
  in `wine-prefix`: the shared scope held the holder, wineserver, services and explorer, each game's
  scope only its umu-run container and its game; `/game/front` showed each in turn; closing Minit
  left Nuclear Throne running and on screen (`stays up for 1 more games`); the last game out ran
  `wineserver -k` (exit 0) and the shared scope ended. Minit showed its own GameMaker error box
  (an async HTTP event) in that run; it shows with Minit alone too, so it is issue 327, not this plan's.
- Built: the pads play with the mapping of the game in front (`PadOwner::playWith`,
  `ShellApp::padsFollowFront`), on the same virtual pads. Shown in that run: `/game/front` logged
  `the pads play with Nuclear Throne's mapping`, then Minit's, as each came to the front.