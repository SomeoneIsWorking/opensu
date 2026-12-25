---
id: 527
title: Android ends openSU itself while a Windows game plays on the tablet
status: investigating
symptom: during Hades on the tablet openSU's process is gone; its end is not noticed and openSU starts anew
state_items: [S077]
tags: [android, wine, lifecycle]
created: 2026-12-24
updated: 2026-12-24
---

# Android ends openSU itself while a Windows game plays on the tablet

Seen at Hades' first start from openSU on the MatePad (12 GB), 2026-12-24: 50 s in, `lowmemorykiller` ended the shell's
process (`oom_score_adj 700`, 400 MB), leaving `:windows` with the game. After Quit the shell started anew on Home, with
no memory of the game: no played time, no save backup, no Guide menu over it.

Cause: `WindowsGameActivity` runs in a task and process of its own, so the shell behind it is an ordinary background
process, the first to go when a game of 1 GB and more fills the memory. `RetroActivity` is in the same place.

Fix: the game's activity binds `ShellHold`, a service in the shell's process, so the shell counts as in use for as long
as the game's process lives. To be seen on the tablet: the same process before and after Hades.

Seen on the MatePad on 2026-12-25 (Wine for Android 11.22-5): openSU kept its process through Zuma's Revenge, LIMBO and Lara Croft
(0.7.2-898), and through Hades' start up to its menu (0.7.2-925). Left: the same process after Hades ends.

With plan 556 the shell is in front while a Windows game plays, so Android no longer counts it as a background process, and
`WindowsGameService` is bound to it instead of the other way round.
