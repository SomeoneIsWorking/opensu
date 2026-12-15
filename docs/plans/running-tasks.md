---
id: 310
title: A task list of what openSU has running
status: planned
created: 2026-12-15
---

# A task list of what openSU has running

Floated 2026-12-15 (Fedora PC): a task manager of sorts, not for everything on the machine but for
what openSU itself runs: games, the browser when open, a plugin's background service and the like.

## Design

- The same screen as plan 308's Now playing, with sections: Games (here and on paired devices),
  Apps (the built-in browser, the keyboard, a launcher still running), Services (plugin services,
  downloads, hosting for other devices).
- Each entry shows what it is, since when, and its cost in plain terms (CPU and memory share); each
  offers Open where it has a window and Stop, Stop asking first when work would be lost.
- By default only processes openSU started or owns, found through the scopes it already starts them in.
- Asked the same day: an advanced view, a switch on the same screen, lists every process on the
  machine (name, user, CPU and memory), with Stop for the player's own processes.
