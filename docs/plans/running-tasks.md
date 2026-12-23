---
id: 310
title: A task list of what openSU has running
status: done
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

## Progress

- Built 2026-12-16 on the Now playing page (`now_playing_controller`, `task_board`,
  `task_sampler`, `launch::session_scopes`): Games, then Apps (the browser) and Services (the
  stage, the session display, Steam, any other scope of openSU's session) with since when and
  "CPU n% · size" from each scope's cgroup, the game here carrying its own scope's cost; Stop closes
  the browser through its owner and asks before stopping another scope; openSU's own scopes and
  Steam show no Stop. X or the button at the end of the list switches to every process on the
  machine (name, user, CPU and memory, busiest first), Stop asking first, offered only on the
  player's own processes. The page looks every two seconds off the loop, only while open.
  Shown 2026-12-16 on Fedora (hidden run, Kirby & the Amazing Mirror, plus a scope
  `opensu-<pid>-helper.scope` started beside it): Games showed Kirby with its scope's memory,
  Services showed "helper" with Stop; Stop asked "Stop helper?" and, confirmed, the scope was gone
  from systemd and the page; X listed every process with Stop only on the user's own. Not yet
  shown on the Ally; Open for an app with a window and plugin services wait for those owners.

Done 2026-12-23: every part shown on Fedora above. The Ally runs the same page; nothing in it is the
machine's own.
