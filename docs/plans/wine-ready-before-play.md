---
id: 374
title: Wine is up before Play, so a Windows game starts as fast as the game itself
status: planned
created: 2026-12-19
---

# Wine is up before Play, so a Windows game starts as fast as the game itself

Asked 2026-12-19 (Fedora): the user is annoyed that Wine needs a warm-up at all and wants it countered.

## Where the time goes (the Ally, 2026-12-19, bit Dungeon II through fumarole)

| Stage | Time | Owner |
|---|---|---|
| Play to the shared session's start | 0 s | `launch::SharedSessions` |
| umu-run: steamrt4 check, pressure-vessel container, Proton up | ~3 s | umu-launcher, GE-Proton11-19 |
| `wineboot`, services and desktop in the prefix, holder ready | ~9 s | `library::wine` `protonSession`, fumarole's prefix session |
| Game started in the session to its window | ~6 s | the game (Adobe AIR) |

The first 12 s are Wine's, paid on every first Windows game after openSU starts or after the last
Windows game ended, because the session ends with the last game.

## Design

1. **Measure first.** The shared session logs each stage's end (container up, `wineboot` done, ready)
   with its time since start, so the table above comes from the log on every launch and the later
   steps are judged against it (`perf-units`).
2. **Start the session before Play.** The Proton session of the prefix and runner a Windows game
   would use starts when openSU's shell starts on a machine that has an installed Windows game, in
   the background at low priority, and stays up while openSU runs. It no longer ends after the last
   game. A change of runner or prefix in settings replaces it. Play then only starts the game in the
   running session.
3. **Its idle cost is counted, not guessed.** Memory and wake-ups of the idle session (wineserver,
   services, explorer, the holder) are measured on the Ally. If the idle cost on battery is too high,
   the session starts when a Windows game is focused or its details page opens, rather than at shell
   start, and ends after a set idle time; the plan records which was chosen and the numbers behind it.
4. **Shrink the cold start itself.** For the starts that still happen (first boot, after a runner
   update):
   - `wineboot` runs only when the prefix is older than the runner (Proton's version file in the
     prefix), not on every session start;
   - umu-run's steamrt4 update check moves out of the launch path (`UMU_RUNTIME_UPDATE=0` at launch)
     to openSU's own update check, which runs it in the background.
5. **fumarole and openSU share one session shape.** fumarole's prefix session and openSU's
   `protonSession` start, hold and stop the same way, so both get steps 2 to 4 from one owner.

## Check

On the Ally after openSU starts: the log shows the session up before any Play; Play on bit Dungeon II
shows its window in about the game's own time (~6 s, no Wine stage in the log); a second Windows game
starts in the same session; the idle session's measured cost is written here.
