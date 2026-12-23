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

- openSU draws more often than pictures come. While a stream's picture is up `ui::Shell::framePrint` takes in the
  clock, so no frame counts as a repeat and `ShellApp`'s loop presents at every refresh: twice per picture of a
  60-a-second stream on a 120 Hz screen, four times for a 30-a-second one. The user's Mac was a 60 Hz MacBook Air in
  November (docs/design/lan.md), where a 60-a-second stream is drawn once a picture. Not changed.
- The Mac app was built with vcpkg's own SDL, not openSU's fork, so it could import no picture whatever the decoder
  gave.

## Change made, not seen on a Mac yet

- `hardware_codec_videotoolbox.cpp` decodes to NV12 in an IOSurface, in the range the stream says, and hands its two
  planes on; `gpu2d::ImportedPicture` samples them where they lie, as it does a DMA-BUF's. Read back only where the
  window imports no picture.
- The SDL fork wraps an IOSurface plane as a Metal texture (125e54710), and the Mac build takes the fork
  (`packaging/macos/ports/sdl3`).
- Checked on Linux: the shared path with VA-API (`decoded_picture_test`), and the Mac source's syntax against
  hand-written declarations of Apple's functions. Neither compiled nor run with Apple's SDK.

## Next

- `decoded_picture_test` on a Mac, then a stream there: the log says `pictures imported`, no `remote` warning, colours
  as on the host.
- Measured on a MacBook on battery, before and after, with the same game, size and rate; what is left decides the
  next step (drawing rate against stream rate, codec, bit rate).
