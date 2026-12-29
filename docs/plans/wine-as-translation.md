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

## Census

Any Wine of the fork counts when `WINE_SERVER_CENSUS` names an existing folder: each process and the server keep a small
file there. The fork's `tools/server_census.py` starts a program and names every process and request with its count and time
(`run`), reads such a folder (`read`), or counts some seconds of play (`run --ready GAME --play`, `watch`). `prove` runs a
program with known requests: every count came out exact, in 32 and 64 bit. Clients and server count apart and agree.

A start of a program that ends at once, no server running before, prefix settled, 2026-12-25, both machines busy (load 13
to 15), three runs each; the counts repeat to within 7 requests on Fedora and exactly on the Ally:

| | Fedora | Ally |
|---|---|---|
| Processes started beside the program and the server | 7 | 7 |
| Requests of all processes | 24,000 | 16,105 |
| of which the program's own | 1,561 | 1,173 |
| The program's own code runs after | 1.9 to 2.4 s | 1.6 to 1.9 s |
| of which it waited for replies to its own requests | 24 to 34 ms | 42 to 63 ms |
| The same start with a server and services already up | 0.13 to 0.15 s | 0.21 to 0.29 s |

- The processes are `wineboot`, `services`, two `winedevice`, `plugplay`, `svchost` and `lsass`. `explorer` comes with the
  first window.
- By concept, Fedora and the Ally: registry 50 and 44 %, closing and copying handles 20 and 17 %, files and pipes 12 and
  15 %, memory 7 and 10 %, waits and signals 9 and 10 %, windows under 1 %.
- The longest single wait is not a request. The program waits for `wineboot`, that for `services`, that for the controller
  driver, and `dlls/winebus.sys/bus_sdl.c:sdl_bus_init` waits 1.1 s in `SDL_Init` on Fedora: a program
  that only calls it takes 1.0 to 1.1 s there and 0.3 s on the Ally. The likely reason is the kernel, which takes up to 26 ms
  to close an input device (22 of them: 0.35 s a round); how many rounds SDL makes was not traced.
- The Ally's kernel has ntsync as a module that nothing loads, so Wine there falls back to fsync.

Twenty seconds of I Am Fish's third level on Fedora (ntsync in use, one run, load 33): 3,372 requests a second, 121 ms of
waiting in each second over all its threads, and 11 ms of work in the server.

| Concept | Share of requests | Waited in a second |
|---|---|---|
| waits and signals | 75 % | 103 ms |
| files and pipes | 9 % | 8 ms |
| registry | 10 % | 5 ms |
| handles and names | 3 % | 1 ms |
| windows and messages | 2 % | 1 ms |

Nearly all of the first row is one request, `select`, 2,519 times a second, although ntsync is there. Which wait still goes
that way is not known. The registry is asked 330 times a second during play.

The start before it took a copy of the player's prefix over from GE-Proton: 36 processes and 214,676 requests until the game's own
code ran, 36 s. A settled start of a game was not counted.

Not measured yet: Android and the Mac.

## Held to

- Saves and prefixes stay readable by an ordinary Wine, so a player can always go back.
- Several programs of one prefix at once go on working: a launcher and its game, helper processes, a crash of one of them.
- Wine's own tests fail in no new place, and a fixed set of games (old and new, 32 and 64 bit, .NET, with a launcher)
  starts and plays as before each step ships.
- Games with anti-cheat that expects a real Windows kernel are no better or worse for it.

## State, 2026-12-29 (paused)

One source: geproton-opensu, the fork's branch wine-opensu pins, becomes the one tree. Android moves onto it later; until
then its changes cross over as small commits that can be picked singly.

Step 2 (nothing is waited for or started that nobody asked for) is in that branch and pinned as revision 6; no runner of
it is published or installed. A program that asks for nothing starts one process beside itself instead of seven:

| | Fedora before | after | Ally before | after |
|---|---|---|---|---|
| Processes beside the program and the server | 7 | 1 | 7 | 1 |
| Requests | 24,400 to 24,900 | 5,161 | 16,105 | 4,318 |
| Until the program ran and ended | 1.8 to 1.9 s | 0.26 to 0.35 s | 1.6 to 1.9 s | 0.29 to 0.32 s |

A program that asks for controllers at once gets them in its first answer, in 32 and 64 bit (Fedora; not shown on the
Ally). Left: a program with a window still starts every service, as `explorer` registers a COM class, which waits for all
drivers (window after 1.6 s, 2.4 s before). No game was counted with revision 6. Step 3 (which waits still use `select`
under ntsync) is not begun.
