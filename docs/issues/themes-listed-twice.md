---
id: 333
title: Interface themes listed twice
status: resolved
symptom: the Interface theme picker lists iiSU, Channels, Channels Dark and iiSU Dark twice
state_items: []
tags: [ui, theme, install]
created: 2026-12-16
updated: 2026-12-16
---

# Interface themes listed twice

The player, 2026-12-16, on Fedora: the Interface theme picker shows every theme twice, first the
shipped four with iiSU on top, then the same four again in folder order.

Seen on the Fedora install `0.7.2-217-gd649ee3e7`, which runs from the versioned
`~/.local/lib/opensu/<version>/` tree. The player's theme folder `~/.local/share/opensu/interface-themes`
holds `glass`, `glass-dark`, `channels` and `channels-dark`, dated 2026-12-16 10:27, which are
copies of the shipped themes. `ThemeFolders::user()` (`src/theme/theme_folders.cpp`) skips the
user folder only when it is the same directory as the shipped one, which held under the old
unversioned install. Now that the shipped themes live in the versioned tree, the copies show as
user themes. To find: what put them there (an installer step or the old layout), then make the
install own it and leave no shipped copies in the player's folder.

## Resolved (2026-12-16)

Cause: installs of the old unversioned layout put the shipped assets in `~/.local/share/opensu`,
which is also openSU's data folder; `tools/check/versioned.py` `place` moved new installs to
`~/.local/lib/opensu/<version>` but left those copies behind, so `ThemeFolders::user()` found the
four shipped themes in the player's `interface-themes` and its same-folder check no longer matched.
The 10:27 dates were an install of that layout on the morning of 2026-12-16.

Fix: the versioned install removes every file in `<prefix>/share/opensu` that the new tree ships
at the same path, and the folders that leaves empty (`versioned.remove_old_assets`); files it does
not ship stay. The Fedora install removed 273 such copies, `interface-themes` among them, and the
player had no themes of their own there. Test: `tools/check/tests/test_versioned.py`.
