---
id: 134
title: The uninstall confirmation opens with Uninstall focused
status: wontfix
created: 2026-12-01
updated: 2026-12-01
---

# The uninstall confirmation opens with Uninstall focused

Status: by design, for the player to decide.

Found 2026-12-01 on the Mac by mac-rc (Painted Wall 0.6.0-688-g2a13c77f): `/details/row "Dust > more >
uninstall"` shows "Uninstall Dust: An Elysian Tail?" with focus on the red Uninstall button
(`screenFocus` dialog/1), so one stray A deletes the game. Focus should start on Cancel.

This is the recorded behaviour, not a defect: `uninstall-games.md` says the confirm opens with
Uninstall focused "so A, A uninstalls and B keeps the game", from gpu2d's `confirm` rule (a confirm
opens on its action, gpu2d 16377c3). Changing it would change every confirm, or make uninstall
an exception to that rule; left as it is until the player chooses.
