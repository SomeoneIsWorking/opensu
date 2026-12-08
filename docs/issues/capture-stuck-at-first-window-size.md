# Remote play stays at the size of the game's first, tiny window

Status: open; cause found 2026-12-08 (below), not fixed.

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

Renegotiating the live link in place (`pw_stream_update_params` with a new EnumFormat) does not
fix this. PipeWire would then renegotiate every link on Gamescope's port, and `HostedPicture`'s
link, which asks no size, fixes the exact size at 0 (the whole screen). Whichever link renegotiates
last decides the size.

## Proper fix (not done; the user decides)

Make one PipeWire link per Gamescope node in the process. A stage capture, owned where both
`RemotePlay`'s host and `ShellApp` can reach it, would hold that link and hand each frame to the
host's picture and to `HostVideo`. It would carry remote play's size ask, and the host's picture
would scale whatever size comes. It also needs one buffer kind that both can read:
- DMA-BUF, with `HostVideo` mapping the linear NV12 or importing it into the encoder, or
- a second node in the Gamescope fork.

This crosses `stream` and `app`, and it can only be shown by running remote play with the host's
screen showing the game. The plan requires that case: `plans/remote-play-together.md`, "The host's
screen goes on showing the game." Status stays open.
