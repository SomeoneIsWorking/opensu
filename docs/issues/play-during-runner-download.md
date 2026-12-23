---
id: 275
title: Play during the Wine runner's download says no runner is installed
status: resolved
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
which lists that download's progress. Tested in `wine_test`.

Shown 2026-12-23 (Fedora, 0.7.2-623) in an openSU with an empty home and no Wine within reach: while its first
GE-Proton was coming in, Play on Nuclear Throne (Epic) opened Downloads on "GE-Proton 11-19, Downloading, 3%, 20.4 MB
of 599.0 MB" with the notice "Nuclear Throne needs GE-Proton 11-19, which is still downloading. It can start once
that's done."
