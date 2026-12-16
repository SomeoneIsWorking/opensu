---
id: 331
title: A second update is refused instead of queued
status: resolved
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

## The game's own update button

The player, 2026-12-16: pressing Update on Bloons TD 6 while it was already updating refused with
"cannot update Bloons TD 6: Bloons TD 6 is still updating". The button stays active during its own
update. While a game updates or downloads, its button must show the progress, the way the game's
download button already does, and pressing it opens the downloads page. It must not start the job
again or show an error.

## Emulator and core updates, and Update all

The player, 2026-12-16, on Fedora: emulator and core updates (Azahar, MAME 2010,
Mupen64Plus-Next, Snes9x) sit on the Downloads tab as "Update available" rows instead of with the
updates. They belong on a tab of their own in the Updates section, next to the game updates, and
the Downloads tab lists only what downloads or waits. Each updates tab also needs an Update all
button that puts every update on it into the queue.

## Resolved (2026-12-16)

Cause: `src/app/installs.cpp` `Installs` held one job and `busy()` turned every request made while
it ran into a red refusal; the details page's Update checked only the board's row and the tile
menu and Updates pane did not check at all, so they reached `busy()` too.

Fix: `Installs` keeps a queue. Install, update, verify and uninstall requests that arrive while a
job runs wait in order (`waiting()`); `take()` starts the next once the last report of a job is
taken, and a queued job refused at its turn ends failed with the reason. A game with a job running
or waiting takes no second one (`underWay`). The Downloads page lists the waiting jobs as Queued
after the running one, each with Remove (`Installs::remove`); `EmulatorDownloads` queues emulator,
core and pack downloads the same way. `UpdateRequest` opens Downloads for a game whose job runs or
waits, and the game's button shows "Updating · 42%" or "Updating · Queued"
(`DownloadsBoard::figure`). Emulator and core updates left the Downloads tab for an Emulators tab
of their own in Updates, and Games and Emulators each start with Update all. Proven in a hidden run
with the stand-in legendary: frames in `scratch/queue-proof/frames/`.
