---
id: 538
title: The Install button asks "Not installed." before it installs
status: resolved
symptom: Pressing Install on a game's page opens a box that says only "Not installed." with another Install button
state_items: []
tags: [install, ui]
created: 2026-12-25
updated: 2026-12-25
---

Seen on the tablet with LIMBO (0.7.2-836). `PanelFlow::offerInstall` asked for every install, whatever was pressed. A button
that says Install now installs at once (`ShellApp::playOrInstall`, `PanelFlow::install`); its progress and Cancel are on the
page. The question stays where it tells something, when Wine downloads first (533), and where an install is offered by
something other than that button (the control channel, a launch asked from elsewhere).

Seen on the tablet on 2026-12-25 (0.7.2-845): Install on LIMBO's page started the download at once, with its progress there.
