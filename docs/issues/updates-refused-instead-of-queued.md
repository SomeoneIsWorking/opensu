---
id: 331
title: A second update is refused instead of queued
status: open
symptom: starting an update while another runs shows a red "cannot update X: Y is still updating"
state_items: []
tags: [library, installs, ui]
created: 2026-12-16
updated: 2026-12-16
---

# A second update is refused instead of queued

The player, 2026-12-16, on Fedora: they started an update for The Witcher 3 while Bloons TD 6 was
still updating, and openSU refused it with a red "cannot update The Witcher 3: Wild Hunt —
Remastered: Bloons TD 6 is still updating". Updates (and installs, verifies, uninstalls) should
queue and run one after another, not be refused.

## Where

`src/app/installs.cpp` `Installs` runs a single job, and `busy()` turns every later request into a
refusal. The owner needs a queue: requests wait in order, show as Queued on the downloads page
(issue 6), and can be removed from it. Steam's own queue stays Steam's.

The message also breaks issue 330's rules: it is shown as an error though nothing failed, starts
in lowercase, and chains clauses with a colon and a dash.
