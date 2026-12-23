---
id: 447
title: With PIPEWIRE_NODE set, the picture behind the Guide is black or another Gamescope's
status: resolved
created: 2026-12-23
updated: 2026-12-23
---

# With PIPEWIRE_NODE set, the picture behind the Guide is black or another Gamescope's

Found by the agent on Fedora: in a run whose sound goes to a sink of its own, the Guide menu, Quick
settings and the chord list stood on black, and the shell's log said `Gamescope streams 3840x2160` for a stage
of 1920x1080 and `took 0 frames`. A player who starts openSU with `PIPEWIRE_NODE` naming an output
gets the same.

## Cause

`stream::PipeWireSession::connectInput`: `pw_stream_connect` replaces a stream's `target.object` with
`PIPEWIRE_NODE`, so the stage's link asked for the sink rather than its Gamescope. WirePlumber cannot link a
picture to a sink and took the default video source, the first Gamescope started, here the installed
openSU's. Remote play's sound capture goes through the same call and listened to the named sink
instead of the game's.

## Fix (2026-12-23)

`connectInput` gives the stream its own target back once it is connected. The stage's link also refuses
any other node (`node.dont-fallback`, `node.dont-move`) and waits for its own (`node.linger`). A first fix
(d67596d4a) had only the refusal and left the picture black.

## Shown (2026-12-23)

A hidden run with `PIPEWIRE_NODE` naming a sink, beside the installed openSU's 3840x2160 Gamescope:
the link reads 1920x1080 and took 440 frames in 8 s, and the Guide menu, the chord list and Quick
settings stand over the game.
