---
id: 262
title: A Mac guest tries frame generation it does not have when the stream lags
status: fixed
created: 2026-12-08
updated: 2026-12-08
---

# A Mac guest tries frame generation it does not have when the stream lags

The player, 2026-12-08 (Mac, relayed by mac-rc), on a stream of Zelda3D: Revamped from Fedora:
the first time it lags; it seems to try frame generation and fails, saying it is not installed.

Asked which way, the player, 2026-12-08 (Mac, relayed by mac-rc): it should get frame
generation. The Mac's generator is step 7 of `docs/plans/remote-frame-generation.md`; until it lands a
build without one stays quiet.

The Mac's log (build 7e1629c3): at 18:24:27 UTC 24% of frames were lost or late, the guest asked
for 45 fps, and `[framegen:warn] frame generation for Zelda3D: Revamped is off: this build has no
frame generation`, with the toast "Frame generation is off: …".

Expected: a build with no generator (macOS, Windows) never tries frame generation and says nothing
about it.

## Cause

The editor hides the frame generation settings on such a build (`LayeredSettings`, through
`RemoteFrameGen::built`), but `app/remote_play.cpp:RemotePlay` still read their resolved values for
each session, and Stream rate's "Generate frames" when the guest lowers the rate is the default, so
the first step down called `fillSlowed` and `RemoteFrameGen::open` refused.

## Fix

`RemotePlay` reads no frame generation settings when `RemoteFrameGen::built()` is false: the session's
generation is off and slowed frames are shown as they come. To be seen on the Mac.
