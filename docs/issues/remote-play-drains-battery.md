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

## Found by reading, not measured yet

- On a Mac the video hardware decodes H.264 and HEVC, but `hardware_codec_videotoolbox.cpp` `Decoder::read` then
  copies every picture on the processor, one pixel at a time, to swap red and blue, and `RemotePicture` uploads that
  copy to the graphics chip again. At 1920x1080 and 60 frames a second that is about 500 MB/s read and as much written,
  twice over. Linux hands the decoded picture to the graphics chip where it lies.
- PyroWave, where a Mac build has it, needs a much higher bit rate, so the Wi-Fi radio works harder. Whether the
  user's sessions ran on it is not known.

## Fix to make

- The decoder keeps its picture in the memory it was decoded into (an IOSurface) in the decoder's own NV12, and the SDL
  fork wraps that as a Metal texture, as it does a DMA-BUF; no copy on the processor.
- Then measured on a MacBook on battery, before and after, with the same game, size and rate; what is left decides the
  next step (drawing rate against stream rate, codec, bit rate).
