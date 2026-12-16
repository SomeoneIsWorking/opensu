---
id: 326
title: The shell keeps running after the Gamescope it runs in dies
status: open
created: 2026-12-16
updated: 2026-12-16
---

# The shell keeps running after the Gamescope it runs in dies

Seen 2026-12-16 on Fedora: an ordinary openSU run inside a headless Gamescope, under a
`systemd-run --user` unit. `kill -9` of that Gamescope left the shell running. The unit sat in
`deactivating (stop-sigterm)` for more than 11 s, until the shell was killed by hand.

Expected: a shell that loses its display ends, so its unit or session ends with it.

Not yet traced: whether the shell gets SIGTERM and ignores it while its display is gone, or never
sees the display's loss.
