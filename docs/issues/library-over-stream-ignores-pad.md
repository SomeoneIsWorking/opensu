---
id: 380
title: The library opened over a remote play stream does not answer the pad
status: resolved
created: 2026-12-20
updated: 2026-12-25
---

# The library opened over a remote play stream does not answer the pad

Reported 2026-12-20 on the Ally while streaming Elden Ring from the Fedora host: after going to the
library from openSU over the stream, the pad does not move through it. The Ally's `/state` then
reads `libraryOverGame: true`, `remotePlay: playing`, `inputDevice: pad`.

## Cause

`ShellApp::remoteHasControls` sent the pad's buttons to the stream whenever its picture showed,
unless the Guide menu, a blocking menu or a screen was open; it did not check `libraryOverGame`
as `stageHasControls` does for a local game, so the library over a stream never got them.

## Fix

`remoteHasControls` is false while the library is over the game (53e35d61f, 2026-12-20).

## Shown

2026-12-25, two paired openSUs in hidden runs, the guest playing the host's game: with the library opened from the
Guide menu the d-pad moves its selection and the game on the host hears nothing; back in the game, the pad plays again.
