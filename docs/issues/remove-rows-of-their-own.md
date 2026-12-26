---
id: 586
title: Removing an emulator has a row of its own under each installed one
status: resolved
created: 2026-12-26
updated: 2026-12-26
---

# Removing an emulator has a row of its own under each installed one

Seen by the player on 2026-12-26 on another machine, in Settings › Runners › Emulators › Emulators and
cores: every installed emulator or core is followed by a "Remove ..." row. Removing does not need a row.

Expected: one row an emulator, with removing as a further action of it, reachable by pad, keyboard,
mouse and touch, which asks first and says the saves stay. Chosen beside it: the same for the other
lists with such pairs (shader pack, overlay art, runners, themes), through one way.

The row "Emulators and cores" also reads only how many are installed while an update waits inside; it
says both.

Fixed: removing is the row's second action, as Forget already was on Wi-Fi and Bluetooth: X on a pad or
the keyboard, a right click, a long press, or the button in the bottom bar, which names it. The row
carries what the question says (`SettingsRow::secondaryConfirm`) and `SettingsController::secondary` asks
it for every page and for rows in Quick settings; Forget uses it too. Emulators, cores, the shader pack,
overlay art and Steam libraries have it. "Emulators and cores" reads "1 installed · 1 update".

Left as they are, having no paired row: ROM and game folders and paired openSUs (one row, whose press
removes), a shortcut's keys, and themes (a button on the theme's page). Wine runners and plugins cannot
be removed one by one.
