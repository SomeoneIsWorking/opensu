---
id: 500
title: Watching a remote play stream drains a laptop's battery fast
status: investigating
symptom: the battery of a MacBook, for one, runs down quickly while openSU shows a game streamed from another machine
state_items: []
tags: [remote-play, power, macos, battery]
created: 2026-12-23
updated: 2026-12-24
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

- openSU drew more often than pictures came: `ui::Shell::framePrint` took in the clock while a stream's picture was up,
  so `ShellApp`'s loop presented at every refresh, twice per picture of a 60-a-second stream on a 120 Hz screen and
  four times for a 30-a-second one. Changed, below. The user's Mac was a 60 Hz MacBook Air in November
  (docs/design/lan.md), where a 60-a-second stream is drawn once a picture either way.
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

## A picture is drawn once, when it is due (2026-12-23)

- `ShellApp` draws when the shell itself changed or a picture is due (`followPictureDue`, `LoopRest::draws`), and sleeps
  until the next is or a refresh has passed; the thread that decoded, generated or captured one tells it
  (`LoopRest::pictureCame`). The print takes in the picture's and the touch controls' revisions, not the clock.
- A picture due less than 4 ms before a vblank (at most 0.4 of a refresh) is drawn at that vblank for the next
  (`display::VblankClock::drawAt`), so pictures near the edge do not take turns making it and missing it.
- Drawn at every refresh as before: generated frames near the display's rate, any generated frames where the driver
  tells no vblanks, and there a stream at 0.9 of the display's rate or more.
- The picture of a game on openSU's own stage goes the same way.

Measured on Fedora, the guest shown in a headless Gamescope at 120 Hz, the hidden host on the same PC, vkcube as
1280x720 HEVC, a minute each; other work on the PC moved every figure from run to run:

| Stream | Build | Draws a second | Pictures a second | Decoded to on screen, p50 | Steps off the even one |
| --- | --- | --- | --- | --- | --- |
| 60 | before, 3 whole runs | 119 to 120 | 59 to 60 | 19 to 25 ms | 5, 14 and 38% |
| 60 | after, 3 runs | 59 to 60 | 59 to 60 | 9 to 14 ms | 1, 8 and 26% |
| 30 | before, 3 runs | 120 | 30 | 20 to 25 ms | 3, 11 and 23% |
| 30 | after, 4 runs | 29 to 31 | 28 to 30 | 11 to 13 ms | 4, 9, 12 and 17% |

The pictures short of 30 were lost while the trace these runs write waited for the busy disk. At 60 Hz a 60-a-second
stream stays at 60 draws and as even as before. What goes is the graphics work of every second or fourth draw; the loop
still passes once a refresh for the pads.

Generated frames, 2026-12-24: old and new guests in turn on one host build, a minute each, nothing else heavy on the PC,
the host's sends within 4 ms of even, but for 7% of them in the last old run of the second table:

| 30 to 60 on 120 Hz | Draws a second | Shown a second | In-betweens within 0.02 of t 0.5 | Steps off the even one | Decoded to on screen, p50 |
| --- | --- | --- | --- | --- | --- |
| pair 1, old / new | 120 / 61 | 60 / 60 | 99 / 97% | 0.3 / 0.4% | 43 / 34 ms |
| pair 2, old / new | 120 / 61 | 60 / 60 | 96 / 96% | 0.8 / 0.8% | 42 / 34 ms |
| pair 3, old / new | 120 / 61 | 60 / 60 | 95 / 97% | 0.9 / 0.7% | 38 / 30 ms |
| pair 4, old / new | 120 / 61 | 60 / 60 | 90 / 96% | 1.3 / 0.9% | 46 / 31 ms |

| 60 to 120 on 120 Hz | Draws a second | Shown a second | In-betweens within 0.02 of t 0.5 | Steps off the even one | Decoded to on screen, p50 |
| --- | --- | --- | --- | --- | --- |
| pair 1, old / new | 120 / 120 | 120 / 120 | 100 / 100% | 0.2 / 0.0% | 41 / 35 ms |
| pair 2, old / new | 118 / 120 | 114 / 120 | 76 / 100% | 3.6 / 0.0% | 37 / 34 ms |

The share near t 0.5 follows the host's sends, not the build: in runs on the loaded PC it was 45% (old) and 7% (new)
where 26 and 41% of the sends were over 4 ms off, and 88 to 91% on both where under 5% were. A send that far off moves
the pacer's in-betweens to a quarter and three quarters until the next one.
One defect did come with the change and is fixed: `ShellApp::takeGamePicture` gave the pacer the planned time where that
was later than the display's vblank, so a plan's error was kept (0.7 and 2.2 ms for seconds on end); the plan is now
moved onto the vblanks as last seen (`display::VblankClock::nearest`).
The loop's own instructions, user code only: the same a pass at 120 Hz within 1%, and 13% more a pass at 60 Hz (1.11
against 0.98 million). A new picture alone no longer prints the rest of the shell again (`ui::Shell::chromePrint`),
which saved about 1%; the other 0.13 million a pass, 8 million a second, are outside the draw and not traced.
Not measured: watts, a Mac, a phone or tablet, a real display.

## Fewer pictures on the Mac with the shared picture (open)

A Mac measured on 2026-12-23 (hidden window, 1920x1200 HEVC from Fedora, four runs) drew about 10% fewer pictures with
the shared picture than with the copy: decoded 1420 and 1418 against 1367 and 1330, drawn 1370 and 1291 against 1244 and
1150. By reading, nothing in the new path holds a picture back. The loop made as many passes in all four (drawn and
repeats add up to 1455 to 1476), so nothing slowed it. The decoded count follows the host's captures, with nothing
dropped. The rest, decoded and not drawn, is let go in `GuestVideo::takeFrame`: a pass that finds two pictures due
shows the newer. A hidden window passes on a timer of its own (`ShellWindow::pace`), so uneven sends, or a stream in step
with the edge of a pass, make a repeat and an overtaken picture by turns. Which it was needs a run: the stream's line in
`/state` now counts `missing`, `overtaken`, `overdue` and `apart` (docs/design/lan.md).

## Next

- `decoded_picture_test` on a Mac, then a stream there: the log says `pictures imported`, no `remote` warning, colours
  as on the host.
- Measured on a MacBook on battery, before and after, with the same game, size and rate; what is left decides the
  next step (drawing rate against stream rate, codec, bit rate).

## On the Mac, 2026-12-24

An M2 on mains power, visible window, its display on at 60 Hz, 45 s a run, old 77953675c and new e06f770e7 by turns:

| | Old | New |
| --- | --- | --- |
| Pictures drawn a second | 57.4, 58.2 | 59.2, 58.8 |
| Repeats a second | 1.7, 1.7 | 0.6, 1.0 |
| Total delay, p50 | 28.0, 43.3 ms | 24.5, 24.4 ms |
| Processor | 69.2, 69.1% | 43.7, 40.9% |
| Processor energy | 130, 124 mW | 41, 47 mW |
| Graphics time a second | 105, 137 ms | 202, 190 ms |

The shell draws once a picture (`shell draws`: 4123 to 4135 for a picture alone, 84 for its own change, 0 else). Open: why
the graphics time is higher, which may only be a lower clock, and the whole machine's power on battery. Earlier runs of that
day were made with the display off and are withdrawn. A 60 Hz display has no refreshes to save with a 60 fps stream.

Power at one picture size, 2560x1600, hidden, 40 s, the same M2 and builds:

| | Old | New |
| --- | --- | --- |
| Graphics | 1609 mW | 1611 mW |
| Memory | 1152 mW | 805 mW |
| openSU's own processor energy | 174 mW | 44 mW |

The graphics power is the same, so the higher graphics time above is a lower clock. Graphics time is no measure of cost here.
A hidden run of the old build draws twice the size it is told on a Retina display, so pairs are only comparable after
checking the size of their pictures. One clean pair; the second lost its stream.
