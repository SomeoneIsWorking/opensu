---
id: 6
title: Downloads page: active downloads and their progress
status: resolved
created: 2026-10-14
updated: 2026-12-23
---

# Downloads page: active downloads and their progress

Status: partial. Built and verified by unit tests, a hidden run and the `downloads` parity scene
against stand-ins; real Steam pause, resume, reorder and remove, and a real Epic or GOG cancel, have
not been seen.

Requested: a downloads menu showing active downloads and their progress.

## Decisions

- openSU runs one store job at a time; installs, updates, verifies and uninstalls asked for while
  one runs wait in order, listed as Queued with Remove (issue 331, 2026-12-16). Emulator, core and
  pack downloads queue the same way. Steam's own queue stays Steam's.
- Emulator and core updates on offer are on Updates › Emulators, not on the Downloads tab.
- Finished, failed and cancelled downloads stay listed, latest first, until Clear finished takes them
  off (issue 364, 95b125f2e) or openSU quits.

## Behaviour

- One page lists every download openSU knows of: Steam's queue (its own auto-updates included),
  the store install or uninstall openSU runs (Epic, GOG, Steam's install wizard; uninstalls in
  `uninstall-games.md`) and the emulator or core download. Each row shows the title, the source
  ("Steam tool" for what Steam types a tool: Proton, a Steam Linux Runtime, the Steamworks
  redistributables),
  the state (Queued, Downloading, Paused, Installing, Finished, Failed, Cancelled, Uninstalling,
  Uninstalled), the figures the owner gives (percent; bytes and rate for Steam and emulators; time
  left for Steam), a progress bar while measured, and its buttons. An uninstall has none.
- Order: downloading and installing, then paused, then queued in Steam's order, then the ended
  ones, latest first. "No downloads" when empty.
- Buttons, by owner:
  - Steam, the active download: Pause (pauses Steam's queue, as Steam's own button does).
  - Steam, the paused head: Resume, Remove. A paused download out of the queue: Download now,
    Remove.
  - Steam, queued: Download now, Move up (from place 2 on), Move down (not the last), Remove.
  - An install or update of openSU's own (Epic, GOG, Steam through fumarole): Pause, Cancel. Paused: Resume, Cancel.
  - An emulator, core, shader or Wine runner download: Pause, Cancel. Paused: Resume, Cancel; what waits behind it
    waits on.
  - Steam's wizard before Steam queues the download: Cancel.
  - A job or download waiting in openSU's own queue: Remove.
  - Ended rows have none.
- Pause stops the store's program and keeps what is on disk; Resume starts it again and it goes on from there. The
  next waiting job runs meanwhile. A paused job is forgotten when openSU quits; its files stay and Install goes on
  from them.
- Cancel deletes what a first install downloaded, running or paused. An update that is cancelled leaves the game.
- A row's figures are its bytes and total, its rate and the time left (`library/transfer`). A rate the store's program
  does not give is measured from its bytes (`DownloadsBoard::measure`). The game's page shows the same as "Downloaded",
  and its tile is dimmed under a ring that fills (`Tile::installing`).
- Up and Down move between rows, Left and Right between a row's buttons, A presses, B closes. A
  click focuses a row or presses a button.
- Entry points: the Guide menu's Downloads row (home and over a game), a click on the top bar's
  Downloads badge (shown while a row is live), and the Downloads chord action (no chord by default; Settings › Guide
  chords binds one).
- `/state` has `downloadsOpen` and `downloads`, one `{key, title, source, state, percent}` per row.
- A Steam row's title is the library's title for the app, else Steam's own name for it, else
  "Steam app <id>", chosen again every frame: a title the library gains later replaces the others.
  Steam's tools are not in the library (`library/steam:isSteamComponent`), so they take Steam's
  name.

## Steam's own calls

From Steam's downloads page (`~/.steam/steam/steamui/chunk~2dcc5aaf7.js`), with this machine's
client id "0":

- Pause and resume are `SteamClient.Downloads.EnableAllDownloads(false|true, "0")`; the page has
  no per-item pause for the active download. `PauseAppUpdate` is what a drag out of the queue
  calls, not the pause button, so the earlier proposal to pause with it was wrong.
- Download now / Move to top is `ResumeAppUpdate(appid, "0")`; a drag within the queue is
  `SetQueueIndex(appid, index, "0")`.
- Remove is `RemoveFromDownloadList(appid, "0")`; removing the paused head (`queue_index` 0 while
  the overview is paused) then resumes the queue. The page hides Remove on the active download.
- A row's name is `appStore.GetAppOverviewByAppID(appid).display_name` (`DownloadName` in the
  page); the overview's `app_type` is EAppType, 4 a tool (Proton Hotfix 2180100, Steam Linux
  Runtime 4.0 4183110, Steamworks Common Redistributables 228980 all read 4; a game 1, a demo 8).
- Bytes are `update_type_info[k].progress[2].bytes_in_progress/bytes_total` summed per item (stage
  2 is the transfer); the active download's live bytes, `update_network_bytes_per_second` and
  `update_state` come from the overview.

## Owners

- `steam/downloads:parseDownloads` reads `queue_index`, bytes, rate and `update_state`.
- `steam/download_control:DownloadControl` makes the calls above; app ids must be numeric.
- `app/install_job:InstallJob`: `status()`, a non-consuming state per start; `cancel()` and `pause()`, which stop the
  store's process through its `stop_token` and end the job cancelled or paused. `discard()` is what each store deletes.
- `app/installs:Installs`: the one job running, those waiting and those paused (`pause`, `resume`, `cancelPaused`).
- `net/hold:Hold` pauses openSU's own transfers; one whose connection breaks, as a long pause does, goes on from what
  came (`net::WebClient::download`, Range with If-Range).
- `library/install_log:Meter` reads the bytes, rate and time left that legendary and gogdl print.
- `app/emulator_downloads:EmulatorDownloads::lastFinished()` keeps how the last download ended.
- `app/downloads_board:DownloadsBoard` merges the sources each frame into rows, states, order and
  actions. Pure.
- `app/downloads_controller:DownloadsController` feeds the board, runs a pressed button on the
  row's owner (Steam calls on a worker, one at a time) and fills the page.
- `ui/downloads_page`, `ui/downloads_page_painter`, `ui/downloads_panel`: the page's state and
  geometry, its drawing, and its fade and pointer targets.

## iiSU reference

iiSU has no Downloads screen. Background work appears as Active Tasks:

- `bw.java` keeps `active_task_keys` and `task:<key>:title`, with keys such as
  `romm_download:<hash>` and `update_install:apk`.
- The "Active Tasks" menu is `ye4` and the "Active Task: %1$s" line is `bk2`, with "Cancel current
  task" and "Progress" strings. The queue limit message is "Task queue full" (`u39`).
- These sit inside the notification center (`fn4`, tabs "iiSU Notifications" / "System
  Notifications"), opened with R2 (`tl4.java:147`, `docs/reference/iisu/screens.md` §2). RomM ROM
  downloads report "Downloading %1$s (%2$d%%)" (`g37.java`).

openSU dropped the bell and the R2 overlay (project-state baseline), so the page is openSU's own.
It follows iiSU's content: one row per task with its title, progress and a cancel.

## Tests

- `steam_devtools`: the new fields parsed, the app store's name and tool type; each
  `DownloadControl` expression exact against `tests/support/fake_steam.hpp`, removing the paused
  head resumes, a bad app id asks nothing.
- `install_job`: cancel while asking for a licence, a stub `legendary` cancelled mid-download ends
  cancelled (not failed) and its process is gone, cancel through `Installs`.
- `downloads_board`: merging, order, state mapping, Steam actions, install endings, the Steam
  wizard joining its queue row, Steam unreadable, removal, emulator endings, Steam titles (library,
  Steam's name, app id; a later library title replaces them) and tool rows.
- `downloads_controller`: Cancel reaches `Installs` (stub `legendary`) and `EmulatorDownloads`
  (fake release host); each Steam button sends its call to a fake Steam; a refused call is told.
- `downloads_page`, `control_channel`, `breadcrumb_trail`, the Guide menu, shortcut and pointer
  tests.
- Parity scene `downloads` (`tools/screenshots`, `--parity`): a run of its own with a stand-in
  `legendary` whose install logs 42% and waits.

## "Steam app <id>" rows (2026-10-27)

The player: some Steam updates show as Steam app and a number. Reproduced with the player's Steam
(Isolated, hidden openSU in headless Gamescope, `scratch/steam-titles/tools/live.py`): Proton
Hotfix (2180100) and Steam Linux Runtime 4.0 (4183110) listed as "Steam app 2180100" and
"Steam app 4183110". Cause: `app/downloads_board:DownloadsBoard::applySteam` named a row only from
the library, which leaves Steam's tools out, and kept the first title it set, so even a game the
library learnt of later stayed "Steam app <id>". Now `steam/downloads:parseDownloads` carries
Steam's name and tool type and the board picks the title every frame; the same queue then read
"Proton Hotfix" and "Steam Linux Runtime 4.0", source "Steam tool"
(`scratch/steam-titles/shots/{before,after}-downloads.png`).

## Not done

- No cover art or store badge on a row; the source is text.
- A cannot reach the top bar's Downloads badge.
- Unverified: Steam's buttons against a real Steam client, a real Epic or GOG cancel, the page over
  a game in Gamescope.

2026-12-23: the page has Pause, Resume, Cancel and Game page on every store's download, with amounts, speed
and time left ([downloads-clear-and-cancel](../plans/downloads-clear-and-cancel.md)). Shown in a hidden run on
Fedora. What is under Not done is no defect of the page: rows stay text, and the Steam client's own buttons
matter only where Steam is set to the client.
