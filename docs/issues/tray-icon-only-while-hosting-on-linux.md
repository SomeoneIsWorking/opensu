---
id: 589
title: The tray icon shows on the Mac and while the device hosts nothing
status: investigating
symptom: openSU has an icon in the Mac's menu bar, and in the tray while Host games for other devices is off
state_items: []
tags: [macos, linux, tray, streaming]
created: 2026-12-27
updated: 2026-12-30
---

# The tray icon shows on the Mac and while the device hosts nothing

Asked 2026-12-27 on the Mac (M2 MacBook Air). The icon is there to tell that a Linux desktop is still serving games to other
devices. The Mac needs none, since the Dock always shows openSU. With hosting off, no system needs one.

## Done

`WindowAway` (`src/app/window_away.*`) owns the icon and makes it when hosting starts and removes it when hosting stops, showing a hidden
window first. On the Mac there is no icon: with hosting on, closing the window hides openSU as Command-H does, and the Dock shows it again.
Windows keeps the icon while hosting, since nothing else brings its window back. The `window_away` test covers what the window's close does in each case.

Still to show: the icon coming and going on a Linux desktop, and the Dock bringing the window back on the Mac.

On the Mac 2026-12-30: the Dock part is not seen. A hidden run has no window to close or bring back, so it takes a click on the Dock in a shown openSU
with Host games on.
