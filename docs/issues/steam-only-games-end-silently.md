---
id: 536
title: A game only Steam can start is a dead end when Steam comes through fumarole
status: open
symptom: Lara Croft and the Guardian of Light started through fumarole ends after three seconds, or since fumarole 4b4c063 with an error
state_items: []
tags: [steam, fumarole, launch]
created: 2026-12-25
updated: 2026-12-25
---

Some older games (Valve's Custom Executable Generation) ask the running Steam client before they start; fumarole's
`docs/issues/ceg-games-need-steam.md` has the evidence. With Steam added through fumarole, or a game picked to run through
fumarole, openSU starts them there and they cannot run.

Asked on 2026-12-25: an error is no help to someone who wants to play. Where the Steam client is installed, openSU starts
such a game through it by itself. Where it is not (Android), it says so plainly.

fumarole knows it at the launch, from app info it asks Steam for, not in its offline list of installs.
