---
id: 650
title: A running game set aside to disk and resumed later
status: in-progress
created: 2026-12-30
updated: 2026-12-31
---

# A running game set aside to disk and resumed later

**Now (user, 2026-12-31):** any game can be suspended, by one of two ways behind the same Suspend game. A game with the SDK's
suspend takes the SDK's way: it writes its own state to disk, closes, and goes on from there at its next start. Every other game takes
the global way: openSU writes the whole running game to disk (below, "A whole game on disk"). Either way it is on disk and outlives a
restart of openSU; none is ever held in memory. A game the global way cannot save goes on running, and openSU says why. This replaces the
decision of earlier the same day that only games with the SDK could be suspended. Until the global way is in openSU, only those with
the SDK show Suspend game. The SDK's way, in section "A game that suspends itself", without its fallback to holding in memory:

1. The contract's `suspend` and `resume`, the example port and `port_check` (96d5c63e0) again, without the freezer.
2. Suspend game in the Guide for a port that says it can now, or its reason why not; the tile, the page and Now playing say
   Suspended, with Resume and Start fresh.
3. The Guide has Close game and Suspend game, two buttons of their own, and the same two while the game is streamed (user,
   2026-12-31): there is no End remote play any more, closing never suspends, and a guest suspends the game itself. This
   replaces what was written before, where ending remote play left the game suspended.
4. A real port.

Element 3 written 2026-12-31: the host tells its guest whether the game can be suspended (`PacketKind::Suspend`), the guest asks
with the same packet, and the session ends once the game has. Close game always closes. Only a guest whose device went quiet and
did not come back within the seat's two minutes leaves the game suspended, or closed where it cannot be. Seen with two
hidden openSUs and the example port: suspended from the guest's Guide, resumed, closed. Installed on the Ally 2026-12-31; on the PC at
its next start.

Seen on the PC with the version before this (0.7.2-1277), 2026-12-31: Clair Obscur, streamed to the Ally and ended there at 12:23, was
held in memory for five hours although the player meant it closed. It kept 4.5 GB of graphics memory, and the 3.1 GB moved out went to
zram first, so to main memory again. Element 3 and the end of holding in memory are the fix for both: closing closes, and a
suspended game holds no memory. In effect on the PC once openSU starts anew there. Asked with it: the host's own screen and desktop say
plainly when a guest's game is closed or suspended after a lost connection. Written 2026-12-31 (`app/lost_games`): a desktop
notification at once unless openSU's window has the focus, and a card in openSU that waits until someone uses that device.

Written 2026-12-31: 1 to 3. The page says when it resumes from and offers Start fresh, as after Save and close. A tile in a grid has
a moon where a game playing on its host has its triangle; the layouts with plain covers say Suspended under the title. Now playing
lists it with Resume. Seen in a hidden openSU with the example port, openSU restarted in between. Left: a real port.

**A whole game on disk, the global way: tried after all (user, 2026-12-31),** in steps, each shown before the next and none of it in the
product until a real game comes back. The findings below rule out CRIU as it is, not the idea:

1. A small Vulkan program written to disk, closed, and going on in a new process with what it had in graphics memory. First why
   GEM_LIST_HANDLES answered ENOTTY; then either the plugin completed, or a layer between the program and the driver that keeps
   what was created and makes it again.
2. One with a window and sound: a Gamescope and a sound server of its own in the image, or connected again afterwards.
3. A native game, then a Windows one with Wine's server and its ntsync objects.

Trials on a graphics card wait until nobody plays on that machine.

**The global way in openSU (design, 2026-12-31, read from the code, nothing of it built):** the stage (`session/game_stage`) is already
what the trials used, a hidden Gamescope with its Xwayland whose picture openSU shows, that openSU starts again when it ends and whose
names may change (`GameDisplaySource`). So the screen needs no letting go: the stage is saved with its game.

- **Suspend:** the stage and the game are written to disk as one and end; the stage comes up empty for the next game. **Resume:** the
  empty stage ends, the saved one comes back in its place under the same names, and `GameStage` takes its report as any other's.
- **One family:** CRIU saves one tree of processes, and a game is started beside the stage today, in a scope of its own. The stage
  gets a first process nobody leaves (`family` in the trials), and games are started below it.
- **A stage per game:** all running games share one stage today, so saving it would take the others along. Each game gets its own, and
  openSU's browser too, so suspending one never touches another (2026-12-31, in place of allowing only one running game).
  Written 2026-12-31 (`session/game_stages`): a game openSU starts itself gets its own, up as long as the game. Games of one Wine
  prefix share the shared stage, since their Wine server is one, and so do the Steam client's; a game on openSU's own runner needs none.
  Left: the browser opened over a game runs on that game's stage and ends with it.
- **The stage keeper** holds openSU's process open to see it end, which cannot be saved: it has to look its owner up instead.
- **Gamescope's PipeWire stream** (remote play, pictures) comes back cut off: the fork has to connect again.
- **Sound:** a game's connection comes back closed, and not every game opens another. A small sound server per game, saved with it, whose link
  to the real one connects again. Its cost and delay are measured first (`perf-units`), since it would run for every game.
- **Pads:** open input devices are not saved yet; the plugin has to open the seat's pad again.
- **Root:** `host/root_helper` runs CRIU. The images are root's own, written and read by the helper only, and it saves only the caller's
  processes: a restore from files anyone could write would hand out root.
- **Process numbers** have to be free at the resume, which after a restart of the computer they often are not: a PID namespace, or
  numbers from a range nothing else uses.
- **Games in Steam's container** (bubblewrap) hold mounts of their own, not tried; the first version refuses them.

Order: a hidden openSU's own stage with a native game, saved and resumed through the helper on the Ally; then sound; then pads; then Wine.

All three came back on the Ally, 2026-12-31, hidden, each written to disk, ended and restored on the same boot, its pictures looked at:
the window (81 MB; the step before had left Xwayland out, and SELinux refuses Xwayland's own label), a native Super Metroid port with
its sound (290 MB), and Cuphead FPS, a Unity game under GE-Proton11-20 with DXVK (609 MB), with its music and also on ntsync. Wine watches
its written memory through a userfaultfd, which the plugin now makes again. Left before it can be in openSU:

1. A big game (Supraland was tried and quits by itself in the trial's bare prefix, before anything is saved); Wine's fsync; after a
   restart of the computer.
2. The game in openSU's own picture and sound rather than in a hidden Gamescope and sound server of its own: these are saved with the
   game, so they have to let go of the screen and the speakers before and take hold again after.
3. A process number that is taken when the game comes back: a PID namespace per game.
4. CRIU needs root: a small service of openSU's, in openSU OS and as an optional install elsewhere.
5. A game updated, a new driver or kernel in between: refused with the reason, the game started as always.

**Ports that Android closes in the background are part of this plan (user, 2026-12-31, through the coordinator).** A port has one owner
that writes and reads its state, and both openSU's `suspend` and `resume` and leaving the app on Android go through it:

- The aim is the exact moment, as an emulator's save state gives, not the nearest checkpoint or save.
- openSU asks: the port writes the state and closes. Android sends the app to the background: the port writes the same state and
  stays, since Android may end it later without a word; its next start goes on from there.
- When openSU starts the port, what `start` says decides, not a state found on disk. A state the port can no longer read, for example
  after an update, is refused with a reason and kept.
- `suspend` and `resume` only ask; the port does it when its game can and tells the end of each (`suspendDone`, `resumeDone`). Until it
  tells that it went on, the game is still suspended, so a crash on the way loses nothing. Written 2026-12-31, the C++ not built yet.
- The library can only answer from the game's own frames: a game that stands still never answers. openSU therefore limits the wait
  itself, then says that the game does not answer and leaves it running.
- First real port: Zelda 3D, agreed with its session 2026-12-31, after its v0.19.0. A state there is about 27 MB (its session's figure).
- What ports have in common is a library of its own, `shared/game-suspend` (asked by the user 2026-12-31, through the coordinator;
  public, MIT), which openSU's session owns. Written 2026-12-31 with the answers of Zelda 3D, psxport and Borderlands 2 worked in: the
  state file, parts written and read in pieces, asking the game at a frame boundary, a leave with a fallback, the start that goes on.
  Its tests pass on the PC; no game and no Android device has used it. Left: Android's foreground service, only changed pages.
- First to do both sides: X-Men Legends II, 2026-12-31 by its session's own report (26 MB, `port_check --suspend` passes; in no release
  yet). It is the one to try openSU's Suspend game button with.
- X-Men Legends II (its plan 307) and Borderlands 2 (its plan 0061) plan for the exact moment too, and psxport for every PS1 title in its
  framework. The trials below go on for games that are not ports.

**Holding a game in memory was dropped 2026-12-31 (user):** a suspended game has to be on disk, and what was built only held it in memory, so a restart of
openSU closed it. That was taken out whole (0ad5aab5a, 96d5c63e0 with the SDK's `suspend`, 442c577a6, e4b912c4c). What a
whole program on disk takes:

- CRIU 4.3.1 on the Ally wrote a plain program of 300 MB to disk in 0.2 s, and it went on from there.
- A Vulkan program: the save stopped at the `amdgpu` plugin's GEM_LIST_HANDLES call (ENOTTY). Not the driver's doing: the plugin
  takes every device file but /dev/kfd for a render node, and asked this of one of major 10 (render nodes are 226; /dev/udmabuf
  is 10:258). It then saves buffers only: no GPU contexts, no sync objects. Both can be asked for by handle and made again.
- A CRIU plugin of its own (local repository `~/repo/criu-game-state`, 2026-12-31) saves and makes again, at the same numbers, buffers with
  their contents and addresses, contexts, sync objects, and buffers and sync objects shared between files or held as descriptors.
  Shown first without CRIU (`make check`), then through it on the Ally, 2026-12-31, each written to disk, ended and restored:
  - a Vulkan program (`try_on_disk.sh`, 135 MB): goes on counting where it was, its graphics memory right;
  - a sound server of its own with a player and a recorder in it (`try_sound.sh`, 9.5 MB): not one sample lost;
  - a hidden Gamescope with its Xwayland and a Vulkan window (`try_window.sh`, 36 MB): restored, but Gamescope loses its Xwayland at
    once and gives up. Being looked into.
  Memory lent through /dev/udmabuf is lent again from the same memfd. A connection to a program outside the image (D-Bus) comes back
  closed at its other end. CRIU wants a log file as long as it was, so a game's log is cut back first.
  Missing: user memory as buffers, sparse memory, ntsync, waits registered on a sync object's eventfd.
- The way round the outside sockets: the game's own Gamescope, Xwayland and a sound server are saved with it; only Gamescope's
  link to the desktop and the sound server's to the speakers have to let go before and take hold after.
- CRIU refuses a program whose stream socket has its other end outside the image; a game holds such ones to Xwayland and the
  sound server. Expedition 33 also holds some 1900 ntsync objects, which nothing seen there saves.

Save and close on openSU's own runner is a save state on disk and stays. What follows is the plan as it stood.

Asked 2026-12-30 (through the coordinator), ahead of the Ally's network wake-up: openSU should put a
running game away to disk and bring it back later where it was. What matters most is remote play: the
connection drops, or the handheld goes to sleep, and the player wants to go on instead of starting
over. Met with Astro Bot, hosted by the Fedora PC and played on the Ally: the player ended remote play
and pressed the Ally's power button, and the PC closed the game.

It is a feature of its own and not only what happens when a stream ends (user, 2026-12-30): the player
puts any running game aside, on the machine they sit at with no remote play involved, and resumes it
later. The dropped connection is one more way into it. It is for every game openSU runs, whatever
starts it, the Steam client's included.

**Not met (user, 2026-12-31):** a suspended game is meant to be on disk, so that it is still there after openSU or the
machine restarts. What was built holds the process still and lets the kernel swap its memory out, which ends with openSU: a
restart for issue 669 closed a suspended Astro Bot. The freezer is a stopgap on the way and is not called suspend to disk.
Steps 7 to 10 are what is owed.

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

7. A restart of openSU keeps every suspended game: its scope, its Gamescope and its sound sink outlive openSU, which finds
   them again at its next start. Every update restarts openSU, so this comes first.
8. A suspended game is an image on disk that a restart of the machine does not touch, for any game (user, 2026-12-31, said
   again: on disk). Tried first with CRIU on small programs of growing kind: plain, a window in Gamescope, Vulkan, sound, Wine;
   then a real native game and a Windows one. The note above that rules it out was never tried. CRIU's `amdgpu` plugin has
   been given graphics memory (render nodes) to save since 2026-05; it needs root or CAP_CHECKPOINT_RESTORE.
9. A port that can suspend itself (step 5) needs none of that. Astro Bot's session says (2026-12-31) that its whole state cannot
   be written by the port, and that going back to the level's last checkpoint looks feasible (its plan 0025, no date).
10. Where a game cannot be put on disk, the interface says so before it is suspended, and closing one always asks.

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

**Files of the game (2026-12-31).** CRIU refuses to go on when a file the game had open has another size than at the save. openSU never
changes such a file to make it fit: it can be a save, a setting or a shader cache. The game does not go on, the file is named, and the
game can be started as usual. Only logs that openSU itself writes for the game are put back to their size. The trials on the Ally never
resized a file of a real game: each was restored at the first attempt.

- 2026-12-31: a game openSU starts itself has a stage of its own, and the host tells of a game lost with its connection. The tests `stage_return`,
  `game_stage`, `handoff`, `lost_games` and `task_board` pass. Looked at in a hidden openSU with two programs: each keeps its picture beside the
  other, Now playing brings either to the front, closing one leaves the other. Not looked at: the notice on the host, pads and sound with a real
  game. Next: a game with its stage saved to disk and brought back by openSU itself.
