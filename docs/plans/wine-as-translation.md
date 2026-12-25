---
id: 376
title: Wine translates NT's kernel objects to Linux ones, with no server to start
status: in-progress
created: 2026-12-19
---

# Wine translates NT's kernel objects to Linux ones, with no server to start

Third of three plans, after [proton-without-umu](proton-without-umu.md) (375), which gives openSU the Wine fork this
changes. It began as a huge maybe (2026-12-19). On 2026-12-25 the player decided for it, told that it is a much bigger
job than hiding Wine's desktop (556): it is wanted regardless.

## Aim

The user's aim (2026-12-19): Wine should not start at all; it should translate, like a DLL. What
starts today is `wineserver`, which emulates the NT kernel's objects in a process of its own, then
`services.exe` and `explorer.exe` (the service manager and desktop): 0.85 s cold on the Ally, 0.15 s
once up. Wine already translates part of it: Windows threads and processes are Linux ones, ntsync
(Linux 6.14+) makes NT sync objects a kernel driver, and recent Wine reads window and queue state from
shared memory. In the own build, each concept the server still holds is
translated to its Linux counterpart, one at a time, until no server is left:

| NT concept the server holds | Linux translation |
|---|---|
| handles, duplicated between processes | file descriptors passed with `SCM_RIGHTS`, `pidfd` for processes |
| named objects (mutexes, events, sections) | ntsync objects and `memfd` shared memory, named under the prefix |
| registry, with change notices | the prefix's registry files read in each process, file locks, `inotify` |
| windows, their owners and message queues | shared memory between the prefix's processes |

`services.exe` and `explorer.exe` start only when a program asks for a service or the desktop. Each
step is measured against the 0.85 s above, and a game class it breaks (anti-cheat, multi-process
launchers) holds that step back.

## Check

On the Ally: Play on a Windows game logs no `wineserver`, `services.exe` or `explorer.exe` process;
the time from Play to the game's process is below the 0.85 s measured here; a launcher that starts
its game, and a game with helper processes, run as before.

## Wished again

2026-12-25 (Android at hand): the player dislikes that Wine brings a desktop of its own and would have it only run the
game, as a translation layer does. What is seen of it goes with 556 on Android; this plan is the part behind it, the
server, `services.exe` and `explorer.exe`. wine-android already answers waits, signals and some window questions
from shared memory without the server (its plan 0014 and 0026), which are the first steps of the table above.

## Order

Each step ships by itself in openSU's Wine builds and is worth having alone, so stopping between two leaves nothing half done.
A program that needs what a step left out still gets it, started when it asks.

1. A census: a tool that names, for one start and for a second of play, every process Wine starts and every request made to
   the server with its count and time, on Linux, Android and the Mac. It decides the order of what follows.
2. `services.exe`, `explorer.exe`, `winedevice.exe`, `plugplay.exe` and the like start only when a program asks for them.
   Controllers reach a game without them.
3. Waits and signals without the server everywhere: ntsync on Linux, wine-android's shared memory where there is none (done on
   Android 2026-12-25, its plan 0026), the same for the Mac.
4. Windows, their state and message queues in shared memory (begun there with `WindowFromPoint`).
5. The registry read and written in each process, with change notices.
6. Named objects, then handles and processes. With the last of these `wineserver` is not started at all.

One Wine source holds the work for all systems, not a version of it per system.

## Held to

- Saves and prefixes stay readable by an ordinary Wine, so a player can always go back.
- Several programs of one prefix at once go on working: a launcher and its game, helper processes, a crash of one of them.
- Wine's own tests fail in no new place, and a fixed set of games (old and new, 32 and 64 bit, .NET, with a launcher)
  starts and plays as before each step ships.
- Games with anti-cheat that expects a real Windows kernel are no better or worse for it.
