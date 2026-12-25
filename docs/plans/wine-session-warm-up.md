---
id: 374
title: A Windows game no longer waits ~9 s for openSU's own Wine session warm-up
status: in-progress
created: 2026-12-19
---

# A Windows game no longer waits ~9 s for openSU's own Wine session warm-up

Asked 2026-12-19 (Fedora): the user is annoyed that Wine needs a warm-up at all. First of three
plans that build on each other: this one, then [proton-without-umu](proton-without-umu.md) (375),
then [wine-as-translation](wine-as-translation.md) (376).

## Measured (the Ally, 2026-12-19, GE-Proton11-19, fumarole's prefix)

| Run | Time |
|---|---|
| Play on bit Dungeon II to openSU's session ready, umu and Proton | 12 s |
| `umu-run cmd /c exit`, cold: container, Proton's script, Wine | 3.0 s |
| a second `umu-run` while the first runs | 21 s: it waits for the first |
| the same Wine, run directly, cold | 0.85 s |
| the same Wine, a second program with wineserver up | 0.15 s |

The first row was not a warm-up every launch pays. It was the launch on which Proton updated the
prefix for a changed GE-Proton: `config_info` and `.update-timestamp` in fumarole's prefix carry that
launch's minute. Other starts of the same session on the Ally:

| Run (the Ally, `opensu.log`) | Play to session ready |
|---|---|
| bit Dungeon II, 2026-12-19 20:19, prefix updated | 12.0 s |
| I Am Fish, 2026-12-20 14:52, same prefix, nothing to update | 3.2 s |
| Ys X, 2026-12-20 11:16, openSU's own `cscript` holder | 3.7 s |

After the session is up, the game's own `umu-run` takes another ~3 s to join it (bit Dungeon II:
18.95 to 22.02).

The holder's parts (Fedora, 2026-12-22, scratch prefix, two cold runs each while a build ran, so
the times are long but comparable):

| Stage | Time |
|---|---|
| umu-run until it starts the container | 0.8 to 1.2 s |
| container and Proton's script | 1.9 to 4.2 s |
| Wine up, first program running | 3.3 to 4.9 s |
| the holder's own `wineboot` | 0.35 to 0.41 s |

fumarole's holder runs neither `cscript` nor `wineboot`. So the ~9 s is the prefix update, once per
runner change, and the rest is umu's, paid twice per first game.

## Design

1. **The prefix is updated when the runner changes, not at Play.** After openSU installs a GE-Proton,
   and at start when a prefix was last run by another build, openSU's shared prefix and fumarole's are
   brought up to date in the background by joining and leaving their session in
   `launch::SharedSessions`, as a game does. A game started meanwhile joins the same session, so
   nothing ends under it.
2. **The holder runs no `wineboot`.** Proton has booted the prefix by the time its script runs.
3. **The session's start is logged by stage**, so a slow start names its cause.
4. **No second umu-run** is [proton-without-umu](proton-without-umu.md)'s: there a game starts Wine
   itself and joins the running wineserver. Starting the first game inside the session's own umu-run
   would save the same ~3 s, but only until 375 deletes both, so it is not built apart.

## Check

On the Ally: after a GE-Proton change openSU's log shows the prefixes updated with no game started,
and the next Play on bit Dungeon II has its session ready in about 3 s; a second Windows game starts
beside the first in the same session; DXVK is in use.

## Progress

Written 2026-12-22, checked for syntax only: not built, its tests not run, not shown in openSU.

- `launch::SharedSessions` starts and ends a session without holding the others: a slow start keeps
  only its own prefix's games waiting, and they share it. A join can be told to stop. The line
  "is up in" carries the time of the group and of the start command.
- The Proton holder runs no `wineboot`. `library::wine` builds every session in one place
  (`sessionOf`), which logs the build that last set the prefix up, so a start that waited for an
  update shows it.
- `PrefixUpdates` updates openSU's shared prefix and fumarole's in the background. A prefix needs it
  when the build named by the library folder in Proton's `config_info` is not the one its games
  resolve to; `version` holds a prefix version (11.0-100), not the build. A prefix with no
  `config_info` (plain Wine's, or none yet) is left to Play.
- It waits for running games: a session of another build may be up in the prefix, and fumarole's
  sessions are told apart by runner, so two could meet in one prefix.
- The update's session gets the pads' environment a game's would (`PadSource::gameEnvironment`), or
  a game joining it would bring back the camera spin of
  [elden-ring-rt-spins-camera](../issues/elden-ring-rt-spins-camera.md).
- Still to show: the check above, that an update puts nothing on the stage the player sees, and how
  long a Play in one prefix takes while umu-run updates the other.
- Open: a fumarole game pinned to another runner and started during the update gets a session of its
  own in the same prefix, as two such games started together already do.
- Fedora, 2026-12-22 (0.7.2-465), two starts of Flashback with GE-Proton unchanged: the session was up after
  17.6 s and 24.2 s, all but 0.07 s in its start command. The machine was building and swapping (load about 22), so
  this is not the usual time, but it is what Play costs then: every first Windows game pays it again, since the
  session ends with the last game. To time again on a quiet machine, by stage.
- Fedora, 2026-12-25, openSU's own Wine (375) in copies of the player's prefix: a settled session was up after 2.7 to 3.2 s,
  one that first takes Proton's prefix over after 11.2 to 19.3 s. This runner starts no umu, so the prefix update is the
  only wait left there.
