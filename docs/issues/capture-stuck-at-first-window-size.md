---
id: 246
title: Remote play stays at the size of the game's first, tiny window
status: resolved
created: 2026-12-08
updated: 2026-12-08
---

# Remote play stays at the size of the game's first, tiny window

Status: fixed 2026-12-08 (below). Shown on Fedora with the Ally as guest (Roboquest): one link
("the stage's link opens", one "streams on PipeWire node"), opened at the screen's 3840x2160 and
renegotiated in place to remote play's 1920x1080 ask; the host's own screen drew the game while the
Ally decoded 1920x1080 HEVC; Close game asked 0x0 and the link closed. Not reproduced since: a game
whose first window is small (Roboquest's first window is its own now that Xalia is off).

The player, 2026-12-08 (MacBook Air guest, Fedora host), a screenshot of Roboquest's menu in large
blocks at 4.4 Mb/s.

Fedora's log: on `Roboquest shows a window` the capture asked Gamescope for 211x128 and got 212x128;
four seconds later it asked for 1920x1164, and Gamescope went on streaming 212x128, coded at
3.3 Mbit/s. `HostVideo::fit` (`src/stream/host_video.cpp`) fits the capture inside the game's window
size, which was a small first window (Xalia's or a splash) at that moment.

2026-12-08, with Proton's Xalia off (fumarole e7ea3b2): Roboquest's first window is its own, the
capture asks for 1920x1080 and gets it, and the Ally decodes 1920x1080 HEVC. Still open: a later,
larger ask (211x128, then 1920x1164) was not honoured, so a game whose first window is small still
streams at that size.

## Cause (2026-12-08, from Fedora's journal of the 00:03 run)

The re-ask went unheard because a second consumer was on Gamescope's node. At 00:03:25.533 remote
play's capture (`HostVideo`) asked for 211x128 alone on the node and got 212x128. At 25.799, when
Roboquest showed its window, the host's own stage picture (`HostedPicture`, `ShellApp::stagePicture`)
linked a second `ScreenCapture` to the same node 89. At 29.974 remote play reconnected asking for
1920x1164 and was handed 212x128 at once, and Gamescope never renegotiated.

Gamescope publishes one PipeWire node with one output port. Its format and buffers are shared by
every link. While another link keeps the node running, PipeWire 1.6
(`src/pipewire/impl-link.c:link_find_format`, the "only port 0 needs format" branch) gives a new link
the port's current Format. When the new link's EnumFormat does not match that Format, PipeWire uses
the current Format as it is. It never sets a Format on Gamescope, so the fork's
`pipewire.cpp:stream_handle_param_changed` never sees the new exact size. In one sentence:
`src/stream/screen_capture_pipewire.cpp:ScreenCapture::Stream::fit` sends the size ask only through
the Format of a newly connected link, which PipeWire never negotiates with Gamescope while the
shell's `HostedPicture` link holds the same node. The first ask works only because the node is idle
then: the 13:14 run asked for 1920x1080 at 13:14:42 and the shell's picture joined at 13:15:00.

The same shared port breaks the frames too. The second link reuses the first link's buffers
(`impl-link.c:do_allocation`, "reusing output buffers"):
- When remote play links first, the buffers are memfd, and `HostedPicture` drops every frame
  because `hand` takes DMA-BUF only.
- When the host's picture links first, the buffers are DMA-BUF that Gamescope does not mark
  mappable. Remote play's `deliver` then sees no data and sends no frames.

Renegotiating one of two live links in place (`pw_stream_update_params` with a new EnumFormat)
does not fix this either. PipeWire then renegotiates every link on Gamescope's port, and
`HostedPicture`'s link, which asks no size, fixes the exact size at 0 (the whole screen). Whichever
link renegotiates last decides the size.

## Fix (2026-12-08, the user's decision: one link per Gamescope node)

The process holds one PipeWire link to the stage's Gamescope node, owned by
`stream::StageCapture` (`src/stream/stage_capture.*`, the link in `stage_link_pipewire.cpp`), which
`ShellApp` owns. The host's picture (`HostedPicture`) and remote play's host (`HostVideo`) each take
a subscription, and every frame goes to both. The link opens with the first subscription and closes
with the last.

- One buffer kind: Gamescope's linear NV12 DMA-BUFs. The host's picture samples them on the GPU as
  before. `HostVideo` reads the same buffer on the CPU. Gamescope allocates its PipeWire buffers
  host-visible and cached (`rendervulkan.cpp`, `bMappable`), and its memfd path is a CPU copy out of
  that same memory. So the link maps each buffer once (`mmap` of the DMA-BUF, reads bracketed by
  `DMA_BUF_IOCTL_SYNC`) and hands its planes to `HostVideo` during the hand-over, with no copy. All
  of `HostVideo`'s encoders (PyroWave, VA-API through libavcodec, software) take CPU planes, so none
  changes. A buffer that cannot be mapped is logged once ("cannot map Gamescope's buffer for the
  CPU ... remote play gets no frames"), and the host's picture still gets the frame.
- One size ask: `HostVideo::fit` asks through its subscription. The link asks Gamescope in place
  with a new EnumFormat (`pw_stream_update_params`). PipeWire 1.6's `impl-link.c:port_param_changed`
  then puts both ports back to configure and negotiates again, so Gamescope's
  `stream_handle_param_changed` sees the new exact size. Only one link exists, so no other link
  undoes the ask. When remote play's subscription goes, the ask goes with it and the link asks for
  the screen's own size again.
- The host's picture takes whatever size arrives: the shell draws it letterboxed at its own shape
  (`ui::Shell::drawPicture`) and `gpu2d::ImportedPicture` remakes its target on a new size.
- Picture subscribers get each frame first, so `HostVideo`'s encode, which runs during its call, does
  not delay the host's picture.

To show it, run remote play from a guest while the host's screen shows the game, with a game whose
first window is small. Look at the host's journal for:
- `the stage's link opens` once, with no second `Gamescope ... streams on PipeWire node` while both
  run;
- `asking Gamescope for WxH` after each new size, and then `Gamescope streams WxH NV12` at that size
  (Gamescope rounds it to even);
- the guest's decoded size following, and the host's picture still drawn.
