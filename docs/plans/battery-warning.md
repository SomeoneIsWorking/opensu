---
id: 670
title: A warning before the battery is empty, on the screen and on paired devices
status: in-progress
created: 2026-12-31
---

# A warning before the battery is empty, on the screen and on paired devices

Asked 2026-12-31, after a ROG Ally ran from full to 1 % with nobody told, and did not start again until its power was reset
(openSU OS issue 39): the battery is never to get that empty, whoever is using the machine.

openSU OS powers the machine off at 8 %, awake or asleep. openSU's part:

- **20 %, and again at 12 %:** a message over whatever is on the screen, a running game included, and on every paired device that is on.
- **Draining though a charger is connected** (the charger gives less than the machine takes, or nothing): said as soon as it is clear,
  at any level, once for each time it starts.
- **10 %:** the running game is suspended to disk where it can be, so that it goes on after charging; otherwise the message names the
  level at which the machine powers off, so that the player saves. openSU never closes a game by itself for this.
- A machine without its own system behind it (Fedora, Windows, Android, a Mac) gets the messages only.
- Nobody at the screen, as while agents work or a game streams to another device: the paired devices get it all the same.

The messages over a game are those of friends' messages (619), one owner for both.

Written 2026-12-31: the cards at 20 % and 12 % and on a charger that gives too little (`src/app/battery_warning.*`), and the same on every
paired device that is on (`POST /lan/battery`). Left: suspending the game at 10 %, which waits for plan 650.
