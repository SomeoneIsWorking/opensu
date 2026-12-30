---
id: 650
title: A running game set aside to disk and resumed later
status: in-progress
created: 2026-12-30
updated: 2026-12-30
---

# A running game set aside to disk and resumed later

Asked 2026-12-30 (through the coordinator), ahead of the Ally's network wake-up: openSU should put a
running game away to disk and bring it back later where it was. What matters most is remote play: the
connection drops, or the handheld goes to sleep, and the player wants to go on instead of starting
over. Met with Astro Bot, hosted by the Fedora PC and played on the Ally: the player ended remote play
and pressed the Ally's power button, and the PC closed the game.

It is a feature of its own and not only what happens when a stream ends (user, 2026-12-30): the player
puts any running game aside, on the machine they sit at with no remote play involved, and resumes it
later. The dropped connection is one more way into it. It is for every game openSU runs, whatever
starts it, the Steam client's included.

## What happens today (2026-12-30, main d4c19637b)

- The player ends remote play, or its openSU quits: a game started for a guest closes at once
  (`GameLeftEmpty::closes` in `RemotePlay::serviceHost`). That is what closed Astro Bot at 10:20.
- The device sleeps or its Wi-Fi drops: the seat and its virtual pad are kept for 120 s
  (`RemotePlay::seatHold`), the game playing on without its player, and then it closes.

## What is known

- openSU already holds a game still behind another one and lets it go again (`BackgroundGames`,
  `launch::freezeGroup`: the cgroup freezer of the game's own scope), silences it, and lets it go
  before closing it. systemd refuses to stop a frozen scope, so that order stays.
- Tried on the PC with a process of 150 MB: a frozen scope's `memory.reclaim` moved all of it to swap
  in 0.5 s; let go after 5.5 s it went on with its memory unchanged, read back in 0.3 s. No root is
  needed for either file.
- The PC's swap is 8 GB of zram first, then a 32 GB file on disk. What lands in zram stays in RAM,
  compressed, so a game frees less RAM than it held until zram is full.
- Astro Bot holds about 10 GB of memory and most of the 9.5 GB in use on the graphics card. The
  kernel moves a still game's graphics memory out only when another program needs the room; how that
  goes at this size is not tried.
- A true image on disk (CRIU 4.3.1 is installed): not tried on a game. It needs a privilege openSU
  does not have, and it does not restore a program's open connections to Gamescope, Wine's server and
  the sound server, or its state on the graphics card. The freezer is the way taken, so a suspended
  game does not outlive a restart of the PC or of openSU.
- The monotonic clock runs on while a game is held, so a game sees one long step when it goes on.

## Design

- **Suspended** is a state of a running game with one owner: held still, silent, not in front, its
  memory pushed out after 20 s, in steps that stop as soon as it goes on or swap is nearly full.
- A game started for a guest is suspended, not closed, when its last player ends remote play, and as
  soon as its last player goes quiet. Its seat stays with its pad and sound sink, without a time limit,
  so it goes on as player one: from the same device, from one with the linked profile, or on the host.
- Both sides show it: Suspended and Resume on the tile and page, on the host in Now playing as well,
  each with Close game, which asks first and says what is not saved is lost. The Guide's End remote
  play says that the game waits there.
- It counts as no game anywhere else: not as in game, not for sleep, the agents' queue or a new game's
  launch, here or for another guest. `/state` names it apart, and `restart_if_idle.sh` refuses to
  restart openSU over it, since that would lose the player's place.
- The player's own game on the host gets Suspend game in the Guide. A game on openSU's own runner is
  suspended the same way; its Save and close stays, and is the one that outlives a restart.

## Steps

1. The guest's game waits: seat, freeze, memory, Resume on both sides, `/state`, the restart script.
2. Another game beside it, the host's own and another guest's.
3. Suspend game in the Guide on the host.
4. Games the Steam client starts, which have no scope of their own to hold: their processes moved into
   one, or held another way.
5. Proof: first a small Vulkan program with sound and a pad in the lab, held for minutes and for hours,
   its connection cut and its guest ended; then several real games
   of different kinds (native, Windows, an emulator, openSU's own runner), and Astro Bot, hidden, with the astrobot session's help and
   never the copy someone plays.

## Progress

- 2026-12-30: step 3 written: Suspend game in the Guide (`/game/suspend`), for any game with a scope
  of its own or on openSU's runner.
- 2026-12-30: steps 1 and 2 written: a suspended game's session waits apart from the one streamed, so
  the PC streams or runs another game beside it.
- A game that cannot be held (one the Steam client runs) closes as before.
