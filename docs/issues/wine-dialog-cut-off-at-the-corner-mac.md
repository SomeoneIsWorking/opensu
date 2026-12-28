---
id: 599
title: A Windows game's message box is cut off at the window's corner on the Mac
status: open
symptom: the lower right corner of openSU's window shows only the left part of a message box
state_items: []
tags: [macos, wine, embed]
created: 2026-12-28
updated: 2026-12-28
---

# A Windows game's message box is cut off at the window's corner on the Mac

Reported 2026-12-28 on the Mac (M2 MacBook Air) with a picture of Resident Evil 5: its first window, a 657x400 console, fills
openSU's window, and the error box that follows sits at the lower right corner. Only "Application load err" and a part of
its OK button are inside, so the error number cannot be read.

By the picture the view is scaled to the console, and the box, placed for the whole screen, falls outside it. That is not
traced in the code yet. Expected: a message box is shown whole.

The error itself is fumarole's issue 42. Recorded only, as the user asked on 2026-12-28: no fix is started.
