---
id: 144
title: A Painted Wall whose nested Gamescope died keeps running
status: open
created: 2026-12-02
updated: 2026-12-02
---

# A Painted Wall whose nested Gamescope died keeps running

Seen 2026-12-01 and 2026-12-02 on Fedora, in hidden host runs (`tools/screenshots/shell.py`
`HeadlessGamescope`) for the remote play proofs. Once the test closed its headless Gamescope, the
Painted Wall inside it stayed alive under its `gamescopereaper` and ignored SIGTERM; only SIGKILL
ended it. Three of them were left at once. A later host's capture then went to "Gamescope's stream
is unconnected" after its first resize, and its guest got no pictures, until they were killed.

Expected: when the Gamescope a Painted Wall runs inside goes away, it ends cleanly, and SIGTERM
ends it in any case.

Not yet traced: which wait the main loop is blocked in after its Wayland/X connection is gone.
