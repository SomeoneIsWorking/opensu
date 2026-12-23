---
id: 63
title: The NES visual preset has no portrait art of its own
status: open
created: 2026-11-10
updated: 2026-12-23
---

# The NES visual preset has no portrait art of its own

Auto Console on a NES game frames the picture with common-overlays'
`borders/animated-border/img-nes/background.png` (1920x1080). On a tall screen the same landscape
art is letterboxed above the touch controls, so the frame is a thin band around a small picture,
where a portrait layout would stand the controller art below or around a full-width picture.

No logo-free portrait NES art under a licence that allows download was found: overlay-borders'
NES border shows Nintendo's logo, and the other candidates show Nintendo characters
(`docs/prior-art.md`, Visual preset frames).

Fix: find or draw portrait NES art (logo-free, CC BY or more open), pin it in
`assets/visual-presets.json` as the `nes` preset's `portrait` with its picture rect.

## Drawn (2026-12-23)

No free portrait art exists, so it is drawn: port-assets' `console-frames/front_loader_portrait`
(6741179), a grey front-loading console under a television, with no maker's name or logo. The `nes`
preset's `portrait` pins its PNG by commit, size and checksum.

Left: a NES game on a tall screen with Auto Console, seen in a frame.
