---
id: 339
title: The Updates tab shows Update while the update runs, and pressing it closes the page
status: resolved
symptom: a game updating still reads Update on Downloads › Updates; pressing it closes Downloads
state_items: []
tags: [downloads, updates, ui]
created: 2026-12-17
updated: 2026-12-17
---

# The Updates tab shows Update while the update runs, and pressing it closes the page

The player, 2026-12-17: the Updates section shows Update even while that update runs, and
pressing it, which should show the update's download, just closes the page. The button should
read "Updating (51%)" while it updates.

## Where

`src/app/updates_controller.cpp` gave every game and emulator row the fixed text "Update". Issue
331 made the details page's button show the progress, but the Updates pane never asked the
Downloads board.

Pressing a game whose update runs went through `UpdateRequest`, which opens Downloads through
`ShellApp::openDownloads`. That closes every page, the Downloads screen the pane sits on included,
then opens Downloads. During a press the navigator only marks a closed screen as closing and drops
it once the press is handled, so `DownloadsController::isOpen` still saw the screen, switched tabs
instead of opening a new one, and the deferred close then removed it.

## Resolved (2026-12-17)

Fix: `DownloadsBoard::progress` gives a row's figure while its download is queued or under way.
The shell fills each Updates row from it (the game's update, the emulator's download), and the
row's button reads "Updating (42%)", "Updating" before the first percent, or "Queued", following
the download as it moves. Pressed then, the row opens the Downloads tab focused on that download
(`UpdatesController::Hooks::openDownload`) and asks for nothing again; Update all on Emulators
leaves one already downloading. `DownloadsController::isOpen` no longer counts a screen that is
closing, so opening Downloads right after closing it during a press opens it again, and
`ShellApp::openDownloads` keeps the Downloads screen when it is already in front and only switches
its tab. Tested in `tests/app/downloads_controller_test.cpp` (`updateButtonFollowsItsDownload`).
