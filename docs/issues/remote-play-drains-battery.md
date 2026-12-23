---
id: 500
title: Watching a remote play stream drains a laptop's battery fast
status: investigating
symptom: the battery of a MacBook, for one, runs down quickly while openSU shows a game streamed from another machine
state_items: []
tags: [remote-play, power, macos, battery]
created: 2026-12-23
updated: 2026-12-23
---

Told by the user on 2026-12-23, seen on their MacBook. Which build and stream settings it ran is not known yet.

## To find out

- Whether the picture is decoded by the machine's video hardware or by the processor, and in what codec and rate.
- What each shown frame costs: copies, colour conversion, scaling, and how often openSU draws when no new frame came.
- What runs besides: input polling, sound, the network's threads, the menus' own drawing under the picture.
- Measured per guest (MacBook, Ally, tablet) in watts, against the same screen idle and against playing a video of the
  same size and rate in the system's own player.
