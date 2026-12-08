---
id: 116
title: Godot games and the PSX ports have no controller when started from Painted Wall
status: resolved
created: 2026-12-01
updated: 2026-12-08
---

# Godot games and the PSX ports have no controller when started from Painted Wall

Status: fixed.

Reported by the player (2026-12-01, Ally):

> My Godot games and PSX revamped games on Ally, when launched from Painted Wall, controller doesn't
> work, you should also get in contact with the PSX agent because it also uses guide keys to show
> RmlUi, I don't know how it can be solved, maybe we can add a guide passthrough chord like
> Guide + Y? Anyway

The PSX ports open their own RmlUi menu on the Guide button, which Painted Wall takes for its Guide
menu. The player suggests a chord, such as Guide + Y, that passes Guide on to the game.

Reproduced (2026-12-01, Ally, through `/game/launch` of Spyro Classic Collection): the port's log
opens `Xbox Series X Controller` (InputPlumber's pad) in slot 0 and Painted Wall's two virtual pads in
slots 1 and 2, and no press reaches the game. Two causes, both on Painted Wall's side:

- `evdev_pads.cpp:EvdevPads::apply` took the Ally's own pad (`Microsoft X-Box 360 pad`), which
  InputPlumber grabs and presents again, for a pad it failed to hold. The hold then came back empty,
  so the game was not told to read only the virtual pads (`SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT`),
  and that pad got a virtual pad no press reaches.
- `shell_app.hpp`'s focus hook found the game's processes by its hint alone. A games-folder game
  started from its `.desktop` entry has `play.sh` as its hint, which `exec`s the port, so no process
  matched: Gamescope's focus on the port's window read as another window's, and the pads went to
  Away, the virtual pads resting.

Fix: a pad another reader grabbed (EBUSY) is left to that reader, with no virtual pad and no failed
hold (`EvdevDevice::Grab::Elsewhere`); the running game's processes are its launch group's plus its
hint's (`launch::Handoff::processes`), for focus as for the launch's own window wait.

Guide passthrough: psxport opens its RmlUi menu on a plain Guide press on the pad it reads, or Esc
on its window (psxport issue 0213). The chord Guide to the game (Settings › Controls › Guide chords, Guide + Y
as shipped) presses Guide on the game's virtual pad (`input::forwardMap`); a Guide tap still opens
Painted Wall's Guide menu.

Shown (2026-12-01, Ally): Spyro's log opens Painted Wall's virtual pad in slot 0 alone, its window is
"the game" to focus, and D-pad Right sent through InputPlumber's composite device moves its title
picker from Spyro the Dragon to Spyro 2; in Nebula Reset D-pad Down moves the menu from New Run to
Extras.

Guide + Y sent through InputPlumber in Spyro (2026-12-01, Ally) opens psxport's own menu (Display,
Debug, Game, About) and leaves Painted Wall's Guide menu closed.
