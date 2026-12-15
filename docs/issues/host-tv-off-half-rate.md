---
id: 302
title: A Fedora host streams below full rate while its TV is off
status: investigating
symptom: streaming from Fedora with its TV off, the guest's overlay never goes above 30 fps while the game itself runs at 60
state_items: []
tags: [remote, pacing, host]
created: 2026-12-15
updated: 2026-12-15
---

# A Fedora host streams below full rate while its TV is off

Reported 2026-12-15 by the user through the psxport session: Tekken 3 (psxport) streamed from the
Fedora PC with the PC's TV off reached at most 30 fps on the guest; psxport itself presents every
field. The user says they already solved it for openSU by making the compositor independent of the
TV during remote play; no commit, branch or record of that change was found on 2026-12-15 (openSU
and Gamescope fork history searched), so where it lives is asked of the user.

Lead, not traced: with the host's only output off (DPMS), KWin may throttle the frame callbacks or
presents of the nested Gamescope, so the game, and the capture, run slower. The two openSU floors at
30 (the guest's step-down, the Quality priority) must be ruled out first from the guest's log.

Reproduce: Fedora host, TV off, a 60 fps game, any guest; compare Gamescope's capture rate and the
game's present rate against a run with the TV on.
