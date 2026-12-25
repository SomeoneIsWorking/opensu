---
id: 570
title: Dust crashes in about half its starts on the Mac's arm64 Wine
status: investigating
symptom: Dust An Elysian Tail (Windows) ends in System.IndexOutOfRangeException in FNA's LzxDecoder.Decompress while loading; the screen stays black and openSU shows it running
state_items: []
tags: [macos, wine, fex]
created: 2026-12-26
updated: 2026-12-26
---

# Dust crashes in about half its starts, on the Mac

Reported 2026-12-26 by the Mac's session, on the player's M2 Mac: openSU ada3816f6, fumarole 0b8e98b, Wine
`wine-arm64-df571d4-fex-829c048`.

- 3 of 15 starts through openSU crashed, all three the first game start after openSU opened (3 of 5 such
  starts, 0 of 10 later ones). Started by fumarole alone on the same Wine and prefix: 0 of 16, 10 of them with
  the processor kept busy.
- The exception comes from `Dust.Game1.LoadInitContent`, unpacking a content file. The files verify clean.
- openSU's start-up work is ruled out. With a new openSU for each start, 5 of 10 crashed when Dust was started
  15 s after openSU opened and 5 of 9 after 75 s, so the 0 of 10 above does not make later starts safe.
- FNA filling its decompression tables where a second thread can see them half done (geproton-mac
  `docs/issues/0015`, fixed in the FNA fork, 527c958) is not the cause, or not the only one: on the draft
  `wine-arm64-6257abe-fex-829c048`, which has that fix, 12 of 20 starts crashed with the same exception,
  against 10 of 19 before it.

Cause unknown; the Mac Wine's session is looking for another. A build that passes the same 20 starts is
published, then the release index is refreshed.

The black screen that stays is Wine's debugger holding the crashed program: the Mac's Wine does not set
`ShowCrashDialog` to 0 in `wine.inf`, as the other builds do (540). Turned off in the Wine fork, 6257abe,
which no published release has yet.
