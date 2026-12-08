---
id: 263
title: The Ally looks blurry and Icon size does nothing
status: fixed
created: 2026-12-08
updated: 2026-12-08
---

# The Ally looks blurry and Icon size does nothing

The player, 2026-12-08 (device not stated, about the Ally): the Ally looks blurry and the icon size setting does
not work.

Expected: Painted Wall on the Ally draws sharp at the screen's own pixels, and Settings' Icon size
changes how large the shelf's tiles are.

## Icon size

The Ally runs the Channels theme, whose Home is a set page (4 x 3 channels).
`ui/home_layout.cpp:HomeLayout::layoutSetPage` sized its cells to fill the page and never read the
icon level; a test held that on purpose ("the icon size leaves a set page alone"), a rule of
ours, not the player's. Now an icon size off the default scales a set page's cells, never past one
the page can hold, and the page holds as many as then fit (`docs/design/interface-themes.md`, "The
page"). Shown on Fedora 2026-12-08 in hidden runs under Channels at 1920x1080: the default level
shows the 4 x 3 page, level 20 two large channels to a page.

## Blur

The Ally's KDE runs its panel at 1.5x (1920x1080 at a logical 1280x720). Painted Wall's window was
an X11 one on Xwayland (`xwininfo`: "Painted Wall" 1280x720), which KWin stretched 1.5x: SDL picks
X11 over Wayland on KWin unless told, and only the Gamescope session's `session::readMonitor` asked
for Wayland first. `app/shell_window.cpp:ShellWindow` now asks for `wayland,x11` on a Wayland desktop
(`ShellWindow::Options::waylandDesktop`, from `Config::desktopWaylandDisplay`; gpu2d
`WindowOptions::videoDrivers`); Painted Wall's own session stays on Gamescope's Xwayland. Shown on
Fedora 2026-12-08 (KDE at 2.5x): the window is a Wayland one, "2.5 pixels per dp on 3840x2160", its
text sharp at the panel's pixels. Shown on the Ally 2026-12-08 (the player's own launch of the
22:44 build): "[display] 1.5 pixels per dp on 1920x1080: the window system's", no "Painted Wall"
window on Xwayland, and a screenshot's text sharp at the panel's 1920x1080.
