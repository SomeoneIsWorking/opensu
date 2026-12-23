---
id: 139
title: A remote game is shown inside a black border
status: resolved
created: 2026-12-01
updated: 2026-12-23
---

# A remote game is shown inside a black border

Status: fixed in the Gamescope fork (b8dfe095); proof on fedora pending.

Reported 2026-12-01 from the Mac, playing remotely from a Fedora host: there is padding around the
picture, with the game set to borderless. The screenshot shows the game's picture inset on every side of the
Mac's window, about 70 px left and right and 65 px top and bottom at 2000x1256, with the stream's
stats in the top-right corner above the border.

Expected: a borderless game fills the remote window, with bars only where the picture's shape
differs from the window's.

Measured 2026-12-01 by the Mac session on Roboquest from fedora (6ad00928): the guest's own
placement fills its window (fullscreen 2940x1846, no safe-area insets, no touch band, `shape` 0,
placed 0,0 2939x1846; windowed 2560x1552 placed whole), and the host's frame is the window's shape
(1920x1206, 1920x1164). So the border is inside the host's frame, not the guest's letterbox. The
frames measured were Roboquest's main menu, whose artwork has a dark edge of its own; a frame from
play is still needed to tell Gamescope's fit of the game's window (its bars when the game's window
is not the frame's shape) from the artwork. Placed is a pixel short of the width (2939 of 2940),
a rounding loss in the letterbox.

In play (Roboquest's Basecamp, borderless, 2026-12-01): dark edges of 61/62 px top and bottom and
99/100 px left and right in the 1920x1206 frame, the content 1721x1083, the frame's own shape
shrunk by 0.896.

Cause: the Gamescope fork's `paint_pipewire` (`src/steamcompmgr.cpp`) sets the output size to the
stream's frame but leaves the nested size at the host's screen (1920x1080), and
`calc_scale_factor_scaler` fits the window against the nested size: the game's 1720x1080 window
(the guest's shape at the screen's height) gets a scale of exactly 1 and sits centred in the
1920x1206 frame, 100 px and 63 px short on each side.

Fix: while painting the stream, the nested size is the frame's too, so the window is fitted to the
frame. The fork's picture pointer reads the same fit, so pointing follows it.

Shown 2026-12-23 between two hidden openSUs with the fork's fix in the pin: the game reaches the top
and bottom of the guest's screen, with bars only where its shape is narrower than the screen's
([streamed-game-window-keeps-screen-size](streamed-game-window-keeps-screen-size.md) was a second
cause of a border, for games below the screen's size).
