---
id: 251
title: The install progress panel should not show
status: open
created: 2026-12-08
updated: 2026-12-08
---

# The install progress panel should not show

Status: fixed in code 2026-12-08; to be seen on the next Install.

The player, 2026-12-08 (MacBook Air, Esc hints), a screenshot of the panel that covers the details
page after Install: "Zuma's Revenge", "Installing · 35%", a progress bar and "Esc Hide": "we don't
need to show this imo".

Expected: Install starts the download without putting a panel over the screen; its progress shows
where downloads already show (the details page, Downloads, the top bar).

Fix: `src/app/panel_flow.cpp:PanelFlow::startInstall` (and the licence's Accept) no longer push the
progress card; the install's progress shows on the game's Play button ("Installing · 42%") and in
Downloads, and its end is still said ("<title> installed", or why not). A launch keeps its card.
