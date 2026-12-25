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
- Cause, as the Mac Wine's session traced it (geproton-mac `docs/issues/0015`): FNA fills its decompression
  tables where a second thread can see them half done, and Dust loads from two threads at once. Fixed in the
  FNA fork, 527c958.

Left: the fix goes out in the Mac Wine release `wine-arm64-6257abe-fex-829c048`, then the release index is
refreshed and the same 20 starts are counted on it. Until they pass the fix is not shown with Dust.

The black screen that stays is Wine's debugger holding the crashed program: the Mac's Wine does not set
`ShowCrashDialog` to 0 in `wine.inf`, as the other builds do (540). Turned off in the Wine fork, 6257abe,
and in the same release.
