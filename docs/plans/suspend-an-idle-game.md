---
id: 667
title: A game nobody has played for a while is suspended by itself
status: dropped
created: 2026-12-30
---

# A game nobody has played for a while is suspended by itself

**Dropped 2026-12-31** with [650](suspend-a-running-game.md), whose suspend it used: there is nothing an idle game could be put
away with. Taken out: the settings, the warning and the idle count.

Asked on 2026-12-30: the user's son sometimes stops playing without closing the game and leaves the device lying there. A setting has
openSU suspend a game that has been idle for too long. Streamed games and games played on the device itself are set apart from each
other; for now the user wants it for streamed games only.

It stands on suspending a running game ([650](suspend-a-running-game.md)), which lands first.

## Design

- Two settings, each Off or a time: **Suspend idle streamed games** (Network › Streaming), the host's own, for the games it runs
  for others, and **Suspend idle games** (Performance), for those played on the device itself, which starts as Off.
- Idle is no input from any player of the game: buttons, sticks past their dead zone, touch, mouse, keyboard. One player who still plays
  keeps it going for all.
- A minute before, the screen says so, on the friend's device as well, and any press keeps the game going. That press does not reach the game.
- Then the game is suspended as from the Guide. For a stream the friend's openSU goes back to the game's page, which says Suspended
  with Resume, so that the device can fall asleep as it would otherwise.
- A long cutscene or a video has no input either: the time is never short, and the warning is there for it.
- A game that cannot be suspended (one the Steam client runs) is left running, never closed: closing would lose what was not saved.

## Progress

- Streamed games, 2026-12-30: built, 15 minutes to start with (`suspendIdleStreamed`, Settings › Network › Streaming); how it works is
  in [lan.md](../design/lan.md), "An idle game".
- Not known to it: somebody at the host who plays along on a pad there in a game started for a guest.
- Games on this device, 2026-12-31 (`suspendIdleHere`, `app/idle_game`): openSU's window has the keyboard, the mouse and the
  fingers of a game on its stage, and it hears every pad. A minute before, "Still playing?" comes up over the game, which gets
  nothing of the press that answers it. Guests in the game count as players. Offered where openSU has its stage (Linux).
