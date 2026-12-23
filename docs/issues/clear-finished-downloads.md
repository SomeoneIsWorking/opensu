---
id: 364
title: Finished downloads cannot be cleared from Downloads
status: resolved
created: 2026-12-19
updated: 2026-12-23
---

# Finished downloads cannot be cleared from Downloads

Reported by the player (2026-12-19, Ally): there should be a way to clear finished downloads; they
stayed listed until openSU quit.

Fix: Guide › Downloads shows Clear finished at the top of the list while any download has ended
(`DownloadsBoard::clearEnded`); it takes the ended rows off, and a download that runs and ends
again is listed again. Checked by `downloads_board` and `downloads_controller`; not yet seen in the
running product.

Shown 2026-12-23 in a hidden run on Fedora: Clear finished heads the list while anything has ended, and
pressing it takes the ended rows off; with nothing under way the page reads "No downloads".
