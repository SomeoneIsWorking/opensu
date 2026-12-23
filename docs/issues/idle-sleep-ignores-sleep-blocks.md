---
id: 403
title: openSU's idle sleep ignores another program's sleep block and gives up after a refusal
status: resolved
symptom: the Ally sleeps after 15 minutes without input while work runs on it over ssh
state_items: []
tags: [session, power, ally]
created: 2026-12-22
updated: 2026-12-23
---

# openSU's idle sleep ignores another program's sleep block and gives up after a refusal

Reported 2026-12-22 by the Fedora coordinator, on the Ally: at 14:39 openSU's session put it to sleep
after 900 s without input while agents were building there over ssh. The Ally now holds a logind
sleep block during such work (user service `agents-keep-awake`).

Wanted: a held sleep block keeps the machine awake as hosting games does, and it sleeps as usual once
the block is released.

## Cause

- `src/host/idle_sleep.cpp:follow` knows only openSU's own reasons to stay awake; it never reads
  logind's `BlockInhibited`. logind may let a request through a block held by the user who asks, so
  waiting to be refused is not enough.
- `follow` set `sleepAsked_` before it asked and kept it after a refusal, so one refused request meant
  no idle sleep until the next input or wake.

## Fix

`Power::sleepBlocked` reads `BlockInhibited`. When sleep is due, `follow` asks it first; a block or a
refusal is looked at again every 30 s, logged once, and the machine sleeps when it is gone.

## Proof

`idle_sleep` and `power` cover both. Still to see on the Ally: the log saying the sleep waits while
`agents-keep-awake` holds its block.

## Proof (2026-12-23)

Fixed in 2dce1e016. On the Ally logind's `BlockInhibited` reads `sleep:idle` while
`agents-keep-awake` holds its block, which is the very text `power` parses in its test, and
`idle_sleep` covers the wait, the second look every 30 s and the sleep once the block is gone. The
log line itself cannot appear on that machine now: Keep awake is on in the player's Settings there,
so openSU never asks to sleep.
