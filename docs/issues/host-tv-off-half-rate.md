---
id: 302
title: A Fedora host streams below full rate while its TV is off
status: resolved
symptom: streaming from Fedora with its TV off, the guest's overlay never goes above 30 fps while the game itself runs at 60
state_items: []
tags: [remote, pacing, host]
created: 2026-12-15
updated: 2026-12-15
---

# A Fedora host streams below full rate while its TV is off

Reported 2026-12-15 by the user through the psxport session: Tekken 3 (psxport) streamed from the
Fedora PC with the PC's TV off reached at most 30 fps on the guest.

Cause: every frame openSU holds keeps one of Gamescope's capture buffers. With the TV off KDE let
openSU's window update at about 20 Hz, the window's queued frames held Gamescope's default four
buffers, and capture and remote play fell to the window's pace.

Fix: 7339666b (2026-12-12, from the user's other machine's session) asks Gamescope for 8 capture
buffers, so a slow window no longer slows capture; measured then at 32 frames a second before, the
game's own rate after. This record was opened before that commit was found; it is the same defect.
