---
id: 451
title: A Windows folder whose first setup is cut short is used half made, without controllers
status: resolved
symptom: under openSU's own Wine a game starts but takes no controller, in every later start too
state_items: []
tags: [wine, input]
created: 2026-12-23
updated: 2026-12-23
---

# A Windows folder whose first setup is cut short is used half made, without controllers

Seen 2026-12-23 on Fedora, in a hidden run of Hello Neighbor under openSU's own Wine with a very busy disk: the first
start ended after 3 minutes ("could not start what the games of ... share (it did not finish)"). The next start came
up at once and the game ran, but no controller reached it: the prefix's `system.reg` had 43,386 lines where a whole one
has about 174,500, and no `winebus` service.

## Cause

Wine writes `.update-timestamp` as its setup begins. `library/wine.cpp:ownBuildSession` took the file as the sign of a
finished setup, so one ended by `launch/shared_sessions.cpp`'s 3-minute limit, a closed openSU or a power cut was never
done again.

## Fix

The session's start keeps `.opensu-setup` in the prefix until the setup has ended, and sets the prefix up again while
that file is there. It waits for the setup with `wineserver -w`: `wineboot` returns after `ntdll`'s 5-minute wait for its
boot event while the setup goes on, and ending the server then left half a prefix again (the second try of 2026-12-23,
70,068 lines). The limit is 30 minutes, as the player can stop the start.
GE-Proton through umu is not affected: Proton writes its version file last.

`wine_test` starts such a session with a stand-in Wine: set up once, and again when the mark is left behind.

Seen 2026-12-23 on Fedora, the disk as busy: the half-made prefix was set up again in 6.5 minutes, past `wineboot`'s own
wait, `system.reg` has `winebus`, and Hello Neighbor started.
