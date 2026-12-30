---
id: 666
title: Windows games on the Mac take long to start and leave a black screen after they end
status: open
symptom: a Windows game takes a long time to appear, and after it exits openSU stays black for a while
state_items: [S066]
tags: [wine, mac, embed, launch]
created: 2026-12-30
updated: 2026-12-30
---

# Windows games on the Mac take long to start and leave a black screen after they end

Reported 2026-12-30 on the Mac: starting a game takes long, and after it exits the screen stays black for a bit.

Measured in a hidden run, Slay the Spire: 9 s from Play to its window with the prefix set up; the first start after a change of Wine
takes 12 to 22 s more to update the prefix. The start reported took 40 s while other hidden test games ran on the same Mac. After the game
closed, 1.6 s passed, nearly all of it the cloud sync, before openSU came back.

openSU held the game's empty view until the launcher itself had ended. It now comes back 0.3 s after the game's last program has closed
(`EmbedSocket::gameLeft`, `Handoff::Hooks::left`), with the game's card saying "Closing…" while the launcher syncs the saves; seen in a
hidden run, under 1 s from the end of Slay the Spire.

The start: a prefix that another plain Wine set up last is now updated in the background, as after a new Proton build
(`library::wine::prefixUpdates`), not at Play; the update took 13 s on the Mac, a start after it 0.9 s. fumarole asks Steam for the
licences, the app info and the Workshop items side by side, 0.6 s less of 2.4 s; the Mac package carries it (fumarole 0.1.2).

The prefix's session now starts beside fumarole's talk with Steam (`SessionJoin`, fumarole's `FUMAROLE_PREFIX_GATE`), and the game's
window is looked for every 50 ms in place of 750. Slay the Spire from Play to its window, hidden runs, taken in turns:
9.0 to 9.5 s before, 6.7 to 7.6 s now, about 4 s of them the game's own loading. With the prefix's update due, fumarole waits for it
before it signs in, as before.
