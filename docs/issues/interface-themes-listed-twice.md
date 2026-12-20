---
id: 269
title: Every interface theme is listed twice on an install under ~/.local
status: resolved
created: 2026-12-08
updated: 2026-12-08
---

# Every interface theme is listed twice on an install under ~/.local

The player, 2026-12-08 23:35 (Ally, photo of Settings › Appearance › Interface theme): more undermining: themes listed twice. The list read iiSU, Channels, Channels, iiSU.

Expected: each theme once: iiSU, then Channels.

## Cause

The install puts the assets in `<prefix>/share/opensu`, which for a `~/.local` install is the
data directory too, so `theme/theme_folders.cpp:ThemeFolders::user` listed the shipped
`interface-themes` folders a second time as the player's (`user/glass`, `user/channels`). It has
been so since interface themes came in (ed98317b, 2026-11-11), on Fedora as on the Ally; none of
the day's calibration commits touched it.

## Fix

`ThemeFolders::user` lists nothing when the player's folder is the shipped one.
`interface_theme_test`'s `oneFolderListsEachThemeOnce` covers it. Shown on Fedora's installed app:
Settings › Appearance › Interface theme stepped through four choices before the fix and two after
(`screenFocus` choice/0 to choice/3, then choice/0 and choice/1).
