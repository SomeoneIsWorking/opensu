---
id: 275
title: Play during the Wine runner's download says no runner is installed
status: open
created: 2026-12-09
updated: 2026-12-23
---

# Play during the Wine runner's download says no runner is installed

The player, 2026-12-09 (MacBook Air), relayed by mac-rc: Play in that case should show the
download's progress.

What happened: openSU 8fab8ecf's start-up check was downloading GE-Proton11-12-macos-9 (79 of
179 MB in `runners/.partial`) with no other runner installed. Play on Zuma's Revenge showed the
error toast "Zuma's Revenge cannot start: no Wine or Proton is installed". A minute later, once the
runner was in place, Play worked.

Expected: Play while the runner a game needs is downloading shows that download's progress, not an
error.

## Fix

`library::wine::prepare` marks a refusal for no runner at all (`Prepared::noRunner`, apart from a
picked runner that is gone), and `ShellApp::startLaunch` turns that refusal, while
`WineRunners::runnerDownload` has a GE-Proton build downloading or unpacking, into a notice ("<game>
needs GE-Proton …, which is downloading; it can start once that is in") and the Downloads page,
which lists that download's progress. Tested in `wine_test`; not yet seen in the product, since it
needs a machine with no runner while one downloads.

2026-12-23: a hidden run downloads no runner (`WineRunners` is read only there), so it cannot show this. Left
to show, on a machine where openSU has no runner yet: press Play on a Windows game while Downloads lists
GE-Proton; the notice names it and Downloads opens.
