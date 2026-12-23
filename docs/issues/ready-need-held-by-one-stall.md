---
id: 479
title: One stall halves a generated stream's pictures for most of a minute
status: open
symptom: after a short freeze of the guest, frame generation shows in-betweens only, 30 pictures a second instead of 60
created: 2026-12-23
updated: 2026-12-23
---

# One stall halves a generated stream's pictures for most of a minute

Found 2026-12-23 on Fedora while proving the vblank times (74), in a hidden host and a guest with openSU's generator
from 30 to 60 a second. The guest process was stopped for 40 ms. One generated frame was then measured as ready 42 ms
after its real frame, against 3 to 5 ms for every other. From there almost only generated frames were shown, about 30 a second,
until the run ended 7 seconds later with `ready-need=37278us`. A second run lost pictures the same way; a third had the
same need (41 ms) and lost only 10.

`frame_gen::ReadyNeed` takes any slower frame as the need at once and lowers it by 2 ms per 64 frames
(`readyLowerStepNs`), so a need of 43 ms takes about 40 seconds to come back at 30 frames a second. Meanwhile the pacer
plans later than the real frames are kept (`PacedFrames` drops what is older than its slots), which is the likely
reason the real ones go missing; not confirmed.

A change is to be checked with `frame_gen_ready_need_replay_test`, which holds the need's rules for real slow frames.
