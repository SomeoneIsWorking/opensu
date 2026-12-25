---
id: 552
title: A streamed game is coded smaller than the guest can show when their shapes differ
status: resolved
symptom: On a phone held upright a 1280x720 game arrives as a 324x720 picture, too blurred to read; on a 16:10 screen a 16:9 game arrives at nine tenths
state_items: []
tags: [remote-play, stream, video]
created: 2026-12-25
updated: 2026-12-25
---

# A streamed game is coded smaller than the guest can show when their shapes differ

Seen 2026-12-25 between two hidden openSUs, the guest an upright 1080x2400 screen, the game a 1280x720 window: its small
text could not be read on the guest.

Cause: `src/stream/host_video.cpp:HostVideo::fit` shrank the picture until it fitted inside the game window's own size, so
that Gamescope's upscale is not coded. The picture has the guest's shape and the game stands in it with bars, so
fitting the whole of it inside the game's size shrank the game too: 324 pixels across in place of 864, and 1728 in place of
1920 for a 1080p game on a 1920x1200 screen.

Fix: the picture is made no larger than shows each of the game's pixels once, its bars beside them
(`HostVideo::worthCoding`; `stream` covers it).
