---
id: 275
title: Play during the Wine runner's download says no runner is installed
status: open
created: 2026-12-09
updated: 2026-12-09
---

# Play during the Wine runner's download says no runner is installed

The player, 2026-12-09 (MacBook Air), relayed by mac-rc: it should show download progress when
Play is pressed in that case.

What happened: openSU 8fab8ecf's start-up check was downloading GE-Proton11-12-macos-9 (79 of
179 MB in `runners/.partial`) with no other runner installed. Play on Zuma's Revenge showed the
error toast "Zuma's Revenge cannot start: no Wine or Proton is installed". A minute later, once the
runner was in place, Play worked.

Expected: Play while the runner a game needs is downloading shows that download's progress, not an
error.
