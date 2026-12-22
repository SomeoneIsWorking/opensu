---
id: 364
title: Finished downloads cannot be cleared from Downloads
status: open
created: 2026-12-19
updated: 2026-12-22
---

# Finished downloads cannot be cleared from Downloads

Reported by the player (2026-12-19, Ally): there should be a way to clear finished downloads; they
stayed listed until openSU quit.

Fix: Guide › Downloads shows Clear finished at the top of the list while any download has ended
(`DownloadsBoard::clearEnded`); it takes the ended rows off, and a download that runs and ends
again is listed again. Checked by `downloads_board` and `downloads_controller`; not yet seen in the
running product.

Landed in 95b125f2e. Left to show in the product, once any download has ended since openSU started:
`POST /guide/pick` `Downloads`, `GET /frame.png` (Clear finished heads the list), `POST /screen/pick`
`downloads/clear`, `GET /frame.png` (the ended rows are gone, one under way stays).
