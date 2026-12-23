---
id: 447
title: The picture behind the Guide can be another Gamescope's
status: open
created: 2026-12-23
updated: 2026-12-23
---

# The picture behind the Guide can be another Gamescope's

Found by the agent on Fedora: with a second openSU's stage running, the Guide menu, Quick settings
and the chord list stood on black, and the shell's log said `Gamescope streams 3840x2160` for a stage of
1920x1080 and `took 0 frames`.

## Cause

`stream::PipeWireStageLink::openStream` names its own stage's node as `target.object` and lets the
session manager choose another when it misses that one. WirePlumber then links the default video source, which
is whichever Gamescope started first: here the installed openSU's stage. A game playing there would
have been shown.

## Fix (2026-12-23)

The stream asks for that node only (`node.dont-fallback`, `node.dont-move`) and waits for it
(`node.linger`).

Left: a run beside another Gamescope that shows the game behind the Guide.
