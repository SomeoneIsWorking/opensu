# Remote play stays at the size of the game's first, tiny window

Status: open.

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
