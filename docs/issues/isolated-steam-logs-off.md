---
id: 149
title: The isolated Steam logs off a second after it logs on, until openSU restarts
status: dead-end
created: 2026-12-02
updated: 2026-12-23
---

# The isolated Steam logs off a second after it logs on, until openSU restarts

Seen 2026-12-02 on Fedora, openSU a8b5aed0/1a5a6387 in Isolated Steam mode (pid 389550,
started 06:28:46 UTC by a systemd-run unit). Its sandboxed Steam (`opensu-389550-steam.scope`)
ended three times: at start (logged on 06:28:53, gone 06:28:56), and on each of the Mac guest's two
Roboquest launches (06:29:17 "Roboquest did not start", 06:31:33 "Steam did not start (failed)").
Steam's own `connection_log.txt` shows `RecvMsgClientLogOnResponse() 'OK'` and then `LogOff()`
about a second later, and `console-linux.txt` a clean "Shutdown". So the client was asked to exit;
it didn't crash. openSU's log has no shutdown of its own in that time, and no test host
touched Steam (theirs ran with `steam=Off`). After the unit was stopped and a new one started
(06:36:22), Steam logged on and stayed up.

Expected: the isolated Steam stays up for as long as openSU runs, and a game the guest picks
starts.

Not yet traced: what asked Steam to exit. Candidates: a `steam -shutdown` left pending from the
instance before (its stop ran while its Steam was ending), or Steam's own single-instance handling
on `~/.steam/steam.pipe`.

Not the Gamescope capture crash (`gamescope-aborts-when-capture-ends.md`): that one killed Steam at
06:40:30, but there is no Gamescope core dump between 06:28 and 06:32, and Steam logged off on its
own while its Gamescope kept running.

2026-12-23: not seen again. The PC's journal has 13 more Isolated starts on 3 and 4 December: every one logged on and
none ended by itself. Nothing kept from 2 December says who asked Steam to exit, so the cause was not found. If it
comes back, look first at the start's `steam -shutdown` for a Steam an earlier openSU left behind
(`steam/orphaned_steam.cpp:OrphanedSteam::stop`): Steam takes it from a named pipe, which the next Steam reads too.
