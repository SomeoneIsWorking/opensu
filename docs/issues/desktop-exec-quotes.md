---
id: 336
title: A .desktop launch line with sh -c and single quotes is stored broken
status: resolved
symptom: adding Wind Waker HD's menu entry stores a split, broken launch command
state_items: []
tags: [library, desktop-entry]
created: 2026-12-17
updated: 2026-12-23
---

# A .desktop launch line with sh -c and single quotes is stored broken

Seen 2026-12-17 on the Ally while adding the Wind Waker HD port. Its menu entry's launch line is
`sh -c 'cd "$(dirname "%k")" && exec ./wind-waker-hd'`. openSU split it at the single quotes and
stored a broken command, so the entry was added from the binary instead. The desktop-entry spec
only allows double quotes, so the port's file is at fault too. openSU should still read the line
the way desktop launchers do (KDE's and GLib's parsers accept it), or refuse the entry with a plain
message rather than store a broken command. The Ally's Wind Waker page also lists an extra "Linux"
copy from the ~/Games folder that may carry the same command.

Cause: `src/library/game_folder.cpp:desktopEntry` split Exec at spaces and double quotes only and dropped
every field code. It now reads the line as a desktop does (`execCommand`): the value's escapes, then a shell's
quotes (`shellWords`), %k, %c and %% filled in, the file codes left out; a line with an open quote is no
entry.

Shown 2026-12-23 in a hidden run on Fedora: an entry with that line, picked in Add a game, is added under its
own name, and Play runs its program in its own folder. Covered by `game_folder_test`.
