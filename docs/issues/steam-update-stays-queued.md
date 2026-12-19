---
id: 368
title: Update on a Steam game says Queued every time and nothing updates
status: open
created: 2026-12-19
updated: 2026-12-19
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
openSU never reads Steam's result, so the row says Queued and the update stays listed.
