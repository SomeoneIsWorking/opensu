---
id: 367
title: Downloads' Updates tabs do not show how many updates each holds
status: resolved
created: 2026-12-19
updated: 2026-12-19
---

# Downloads' Updates tabs do not show how many updates each holds

Reported by the player (2026-12-19, Ally): the tabs inside Updates should show their count the
way the Updates tab does ("Updates (3)").

Fix: `UpdatesController::pendingIn` counts each tab's waiting updates (games, emulators, openSU,
the OS image, Flatpaks), `pending` sums them, and `countedTab` labels every tab, the Downloads
screen's Updates tab included ("Games (2)", "Games" when none). Checked by the update and
downloads tests; not yet seen in the running product.
