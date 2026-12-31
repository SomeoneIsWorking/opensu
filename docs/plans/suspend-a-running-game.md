---
id: 650
title: A running game set aside to disk and resumed later
status: in-progress
created: 2026-12-30
updated: 2026-12-31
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

## A game that suspends itself

Proposed by the user 2026-12-30: a game built with openSU's SDK can say that it has a way to suspend
itself, so that the whole of its memory need not be kept.

- The port says so in `saves` as it stands now (`suspend`, or a short reason why not, such as a
  cutscene). Suspend game, and a guest leaving, then ask the port: it writes its own state to its own
  folder, answers, and closes. Nothing of it stays in memory, on the graphics card or in swap.
- openSU remembers that the game is suspended; the page and Now playing show it as any other. Resume
  starts the game with `start` in `hello` saying `resume`, and the port goes back to where it was
  before its first screen. For a guest the seat and pad are made anew, as in any launch.
- Such a game outlives a restart of openSU and of the machine, which one held in memory does not.
- A port that refuses, does not answer in a few seconds or cannot suspend itself is held in memory
  instead. One that cannot take its state back says why, starts as always and keeps the state.
- openSU's own runner has this already: its resume state is what Save and close writes. Suspend game
  uses it for games on a core that can save states, and holds the others.

## Steps

1. The guest's game waits: seat, freeze, memory, Resume on both sides, `/state`, the restart script.
2. Another game beside it, the host's own and another guest's.
3. Suspend game in the Guide on the host.
4. Games the Steam client starts, which have no scope of their own to hold: their processes moved into
   one, or held another way.
5. A game that suspends itself: openSU's own runner first, then `suspend` and `resume` in the SDK, its
   example port and `tools/port_check`; then a real port.
6. Proof: first a small Vulkan program with sound and a pad in the lab, held for minutes and for hours,
   its connection cut and its guest ended; then several real games
   of different kinds (native, Windows, an emulator, openSU's own runner), and Astro Bot, hidden, with the astrobot session's help and
   never the copy someone plays.

## Progress

- 2026-12-30: step 3 written: Suspend game in the Guide (`/game/suspend`), for any game with a scope
  of its own or on openSU's runner.
- 2026-12-30: steps 1 and 2 written: a suspended game's session waits apart from the one streamed, so
  the PC streams or runs another game beside it.
- A game that cannot be held (one the Steam client runs) closes as before.
- 2026-12-30: seen in the lab (two hidden openSUs, a Vulkan program with sound, no pad): the guest leaves, comes back,
  freezes mid-game (held 5 s later) and comes back, leaves again, the host resumes it, closes it, and the guest closes it
  from its own page. The program goes on at the very step it was held at. 20 s after the hold its memory went from 171 MB
  to 1.6 MB, the rest in swap. The first run found openSU hanging as soon as a guest started a game; fixed before it landed.
- Home and the tile say Suspended on the host as well.
- 2026-12-30: a real game (Capcom vs. SNK 2 Remaster, Vulkan), held as openSU holds one but outside openSU: 5 minutes, 629 MB
  resident down to 4 MB, on from the same frame at 60 a second. Its graphics memory stays taken (openSU cannot move it out). The
  recording of that game was silent before the hold too; a player of a steady tone held for a minute is as loud after as before.
- The Ally has compressed memory for swap and no swap on disk, so a game held there frees less than it had. A swap file is openSU
  OS's to make.
- Left of the proof: a pad's seat over a hold, holds of hours, a real game through openSU itself. Astro Bot asked of its session.
- 2026-12-31: step 5 for the SDK, shown in a hidden openSU with the example port: the contract's `suspend` and `resume`, the example port, `port_check --suspend`, Suspend
  game and Start fresh. Left of it: a guest leaving, a real port, and openSU's own runner behind Suspend game.
- Left to build: Steam-client games.
