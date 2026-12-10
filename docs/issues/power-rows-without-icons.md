---
id: 278
title: Quit and Install session mode have no icons in the guide's Power page
status: resolved
created: 2026-12-10
updated: 2026-12-10
---

# Quit and Install session mode have no icons in the guide's Power page

The player, 2026-12-10 (Fedora): Quit and Install session mode have no icons.

`app/guide_menu_controller.cpp` `GuideMenuController::power` gives Sleep, Restart and Shut down an
icon (`ui::withIcon`), but builds "Switch to desktop", "Switch to session mode", "Install session
mode" and "Quit openSU" without one.

## Fix (2026-12-10)

Every Power row has an icon: Switch to desktop and Switch to session mode a monitor, Install session
mode a monitor with a down arrow, Quit a door with an arrow out (`assets/icons/menu/monitor.svg`,
`monitor-down.svg`, `exit.svg`). Seen in a hidden run's Power page.
