---
id: 368
title: Update on a Steam game says Queued every time and nothing updates
status: open
created: 2026-12-19
updated: 2026-12-23
---

# Update on a Steam game says Queued every time and nothing updates

Reported by the player (2026-12-19, Ally): Updates shows 2; every press of Update says Queued again
and the two stay.

Ally, Isolated Steam, 10:47–10:48 UTC: openSU logs `<game>: update queued` for DELTARUNE (Chapter
1 & 2 DEMO) and Lossless Scaling on each press (`steam_update_job.cpp` reports success once Steam
takes the request). Steam's content log then:
- 1690940 (the demo): `update canceled : Failed to initialize depot 1690941 ... (Missing decryption
  key)`, `removed from schedule (result Missing decryption key)`; its manifest keeps StateFlags 6,
  UpdateResult 8. The account holds no licence for the free demo (fumarole's install says the same:
  `app 1690940 is not owned by this account`, issue 361).
- 993090 (Lossless Scaling): `Update Queued`, then `removed from schedule (result Suspended)`; its
  manifest says StateFlags 4 (fully installed), buildid equal to TargetBuildID, BytesToDownload
  9829504.

## Cause

`SteamUpdateJob::run` (`src/app/steam_update_job.cpp`) ended as soon as Steam took the request. So a
refusal was never read, and the catalog was read again at once, while the manifest still had the
update pending: one Steam applied later stayed listed too.

## Fix

The job follows the update in Steam's queue. It ends well once the app's manifest has no update
pending, and the library is read then. An update still pending and off Steam's queue for 10 s fails
with the manifest's `UpdateResult`: result 8 (missing decryption key) and 5 (no subscription) say the
account has no licence and that a free game or demo gets one from its store page. The Downloads row
keeps that reason. Like an install, a Steam update now holds the one-at-a-time queue until it ends.
Covered by `update_job_test`, `downloads_board_test` and `steam_test`.

openSU does not ask the Steam client for a demo's free licence itself; fumarole does (361).

Left to show in the product, with the Steam client and a game that has an update:
`POST /updates/open` `Games/<title>`, then `GET /state` (`downloads`, `toast`): the row follows Steam's
progress and the update leaves the list once applied; a demo with no licence ends Failed with the
reason.

2026-12-23: Fedora and the Ally both play through fumarole now, so what is left needs a machine with Steam set
to the client, signed in, and a game there with an update waiting.
