---
id: 123
title: Downloads: clearing ended items, and stop versus cancel
status: done
created: 2026-12-01
updated: 2026-12-23
---

# Downloads: clearing ended items, and stop versus cancel

Asked by the player (2026-12-01):

Downloads needs a way to clear finished items such as completed or cancelled ones. Cancelling is
reworked: an active download can be stopped and resumed, or cancelled, and cancelling also removes
what was downloaded so far.

- A Clear option on the Downloads page removes the ended items (finished, failed, cancelled) from
  the list.
- An active download can be stopped, and a stopped one resumed from where it stopped, for every
  store (today only Steam pauses; Epic, GOG and emulator downloads only cancel).
- Cancel ends a download, running or stopped, and deletes what it had downloaded so far.

Builds on [the Downloads page](../issues/downloads-page.md), whose "ended downloads stay listed until
openSU quits" this replaces with Clear.

## Status

2026-12-23: built. A game's download from Epic, GOG, fumarole or Steam, and an emulator's, core's, Wine
build's or pack's, has Pause while it runs and Resume after, and goes on from what is on disk; a file openSU
fetches itself resumes by byte range (`net::WebClient::download`, held by `net::Hold`). Cancel, running or
paused, deletes what was fetched. Shown in a hidden run on Fedora with a stand-in fumarole: paused at 720 MB
of 3.7 GB with nothing more fetched, resumed from there, then cancelled with nothing left on disk; Clear
finished emptied the list. The emulator side is checked by `web_client`, `downloads_board` and
`downloads_controller`, not yet by a real download paused by hand.
