---
id: 406
title: An update dropped the chosen interface theme
status: resolved
symptom: openSU shows the light default although Channels Dark was chosen; the log says user/channels-dark is missing
state_items: []
tags: [ui, theme, install]
created: 2026-12-22
updated: 2026-12-22
---

# An update dropped the chosen interface theme

Found on Fedora, 2026-12-22: the setting is `user/channels-dark` and openSU showed the default.

Cause: the setting was made while the copies of the shipped themes stood in the data folder (333).
Their removal (`versioned.remove_old_assets`) left the setting naming a folder that is gone, and
`src/theme/theme_folders.cpp:ThemeFolders::folderOf` looked for a `user/` theme nowhere else.

Fix: `folderOf` answers with the shipped theme of the same name when the player's is gone, under
the shipped id, so the picker shows it as chosen and steps on from it. Console art themes follow the
same rule. Test: `tests/theme/interface_theme_test.cpp`.

Seen on Fedora, 2026-12-22 (`0.7.2-516`): the setting still `user/channels-dark`, the screen Channels Dark, the
picker showing it as chosen.
