---
id: 123
title: Downloads: clearing ended items, and stop versus cancel
status: in-progress
created: 2026-12-01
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

In progress. Clear finished is built (95b125f2e, 2026-12-19,
[clear-finished-downloads](../issues/clear-finished-downloads.md)), not yet seen in the running
product. Not built: stopping and resuming Epic, GOG and emulator downloads, and cancel deleting what
was downloaded.
