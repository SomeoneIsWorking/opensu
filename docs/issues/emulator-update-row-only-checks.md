---
id: 585
title: Settings › Emulators says "1 update" and pressing it only checks again
status: resolved
created: 2026-12-26
updated: 2026-12-26
---

# Settings › Emulators says "1 update" and pressing it only checks again

Reported on 2026-12-26: with an update waiting, the Check for updates row reads "1 update", but a press
runs the check again, and nothing there tells where the update is installed.

Expected: the row leads to where the waiting updates are installed, and says so. What it counts is what
is listed there. The same trap may be in other rows that count updates.

Cause: `emulator_settings.cpp:page` put the count of `EmulatorDownloads::updates()` in the value of the row
whose action is `checkUpdates()`; no row led to the list of them.

Fixed: with updates waiting the row is "Emulator updates", reads "See 1 update" and opens Downloads › Updates ›
Emulators; with none it checks. The row, that tab, the badge and "Emulators and cores" ("1 installed ·
1 update") read the one list, which has the shader pack. A core is in it only while its CRC-32 (or its
release's address) differs from the newest one's, never by date. That tab has Check now. "Get more
themes" and About's Updates had the same bare count and use the same words (`ui::seeUpdates`); both led
to their updates already. Plugins have no updates.
