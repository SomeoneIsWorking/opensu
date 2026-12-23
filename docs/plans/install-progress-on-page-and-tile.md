---
id: 120
title: Install progress on the game's page and tile
status: done
created: 2026-12-01
updated: 2026-12-23
---

# Install progress on the game's page and tile

Asked by the player (2026-12-01, Mac), of the "Installing · 57%" card that opens over a game's
page after Install is confirmed: drop that card once the download is confirmed, put the progress
on the game's page and an iOS-style downloading mark on the tile, and give the amounts too.

Asked again 2026-12-20 (Fedora, streaming to the Ally): the player wants more detail in download
progress, the amount done against the total, such as "5.12 MB / 2.34 GB", wherever a download's
progress shows (the game's page and tile, the Downloads page, update rows).
Also asked 2026-12-20 (the Ally): every download shows how long it has left (its ETA) beside
those amounts.

- No card after Install is confirmed; the game's page shows the install's progress itself.
- The game's tile in the library shows that it is downloading and how far, as iOS shows an app
  that is downloading on its icon (the picture dimmed, a progress ring).
- Progress is shown as amounts as well as a share: "512 MB / 3.45 GB".

## Status

2026-12-23: built. A game being installed has its picture dimmed with a ring that fills as the download goes,
in every tile style; the game's page, the Downloads rows and the update rows read the amounts and the time
left ("360.0 MB of 3.7 GB · 49 s left"). Shown in a hidden run on Fedora with a stand-in fumarole: Celeste's
tile carried the ring and it moved on between two frames 7 s apart; the page and Downloads showed the amounts.
The update rows are checked by `downloads_controller`.
