---
id: 606
title: Binary Domain does not start through fumarole on the Fedora PC
status: investigating
symptom: Play on Binary Domain, run through fumarole, does not bring the game up
state_items: []
tags: []
created: 2026-12-29
updated: 2026-12-29
---

# Binary Domain does not start through fumarole on the Fedora PC

Reported 2026-12-29. About 50 GB of copies of the game were removed by the player: no test makes a copy of it again, it is
read where it is installed.

What the log of Fedora shows: both tries, at 00:29 and 00:30 on 2026-12-29, were remote play from the Ally. fumarole was
never started. The game has more than one way to start, so `src/app/game_launch.cpp:GameLaunch::pickRoute` asked "How
should Binary Domain start?" on Fedora's own screen, where nobody was, and the Ally showed a black picture until its
player gave up. The same held for every question a launch asks (a licence, a consent).

It is not SteamStub: `BinaryDomain.exe` is 32-bit and has no `.bind` section.

Changed 2026-12-29: a game started for another device asks there (`app::LaunchQuestions`, `/lan/play/question` and
`/lan/play/answer`), and here only when the question cannot be passed on. Both devices need this version.

Looked at in the lab (`tools.nat_lab lan-question`, two openSUs and a stand-in game with two ways to start): the question
is on the guest's screen, the host shows "Starting", and the way picked there is the one the host starts.

The game run hidden from where it is installed: fumarole starts it, signs in and fetches its saves, and the game stops at
its own message, "Configuration file not found, please run the configuration tool". `savedata/UserCFG.txt` is written by
that tool and is not among the saves Steam Cloud keeps, so on a new PC "Configure Binary Domain" has to be picked once and
left with "Save and Quit". The tool takes a mouse alone, so its window is now in `assets/setup-windows.json`: the left
stick is the pointer there and R1 clicks. After "Save and Quit", Play came up to the title and Continue went on into the
player's own campaign, all with the installed fumarole of 2026-12-25.

Left: a player's look, from the Ally with both devices on this version, and the stick in the tool with a real pad.
