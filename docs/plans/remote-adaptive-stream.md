---
id: 143
title: Remote play adapts resolution, frame rate and bitrate together
status: done
created: 2026-12-02
---

# Remote play adapts resolution, frame rate and bitrate together

Asked for 2026-12-02 (Fedora session, after the Mac guest dropped PyroWave for its 63 ms decode):
the stream adjusts resolution, frame rate and bitrate as conditions change, with upscaling and frame
generation on the guest.

## Target

- The stream's resolution, frame rate and bitrate all follow what the guest and the link can
  handle while it plays, in both directions.
- The guest scales a smaller picture up to its screen (FSR 1, or the runner's own sampling).
- When the frame rate is lowered, frame generation fills the guest's display back up to its rate.
- A slow guest lowers resolution and rate first. It gives a codec up only when the lowest of those
  still can't keep up.

## What exists

- Bitrate follows the link's loss and queue on the host (`stream::LinkRate`, `lan.md` › Remote
  play).
- Frame rate: `stream::GuestFit` asks for 60, 45 or 30 a second when frames are lost or late, and
  the host codes the asked rate (`stream::FramePace`).
- Codec: a guest decoding PyroWave frames more than 25 ms after their send gives PyroWave up for
  the session (`stream::GuestFit`, `pyroWaveArrivalLimitUs`).
- Upscaling: a picture smaller than the guest's screen goes through FSR 1
  (`gpu2d::Canvas::upscaled`).
- Frame generation on the guest (`RemoteFrameGen`, `docs/plans/remote-frame-generation.md`),
  opt-in per game and global.
- The coded size never changes during a session: PyroWave codes the guest's whole shown size, and a
  hardware codec caps it at 1920 on its longest side (`HostVideo::fit`). It is never capped at the
  game window's own size (`docs/issues/mac-pyrowave-falls-back.md`).

## To build

1. The coded picture never exceeds the game window's own size, for every codec.
2. Resolution as a step the guest asks for, like the frame rate: a scale of the fitted size (1,
   0.75, 0.5), sent in the guest's report and applied by `HostVideo::fit`. Late decoding (send to
   decoded past the limit) steps the scale down before the codec is given up, and calm windows step
   it back up. Loss keeps stepping the rate, and the host keeps stepping the bitrate.
3. One owner on the guest decides the step order (scale, rate, then codec), so the rules don't
   fight. `GuestFit` grows into it rather than a second judge beside it.
4. When the guest has lowered the rate below its display's, frame generation turns on for that
   stretch, where the guest's device can run it. A game or player that turned frame generation off
   keeps it off.
5. `/state` on the guest shows the current scale, rate and codec, and why each last changed.

## Proof

On the Mac guest with Roboquest: the stream keeps PyroWave at a lower scale instead of falling back
to HEVC, or falls back only after the lowest scale; the log shows each step and why it was taken.
On a capped link (`POST /remote/link`), the scale and rate drop and come back up once the cap is
lifted.

## Status

- Step 1 done 2026-12-02: the picture is capped at the game window's size
  (`docs/issues/mac-pyrowave-falls-back.md`).
- Steps 2 and 3 done 2026-12-02 for PyroWave's late decoding: `GuestFit` steps the picture to 75 %
  and 50 % before it gives the codec up, and steps back up after calm windows. Proof on Fedora
  (hidden host and guest, full-screen test game, guest 2940x1846): late at 2940x1846 (175 ms),
  then at 2205x1384 (46 ms), and held at 1470x923 with no fallback. 15 s later it tried 75 % again,
  was late, and went back to 50 %. Still open: lateness on a hardware codec, and step 4 (frame
  generation when the rate is lowered).
- PyroWave is coded at no more than 1.5 bits a pixel (e6a1ff5b), so a smaller picture is also
  fewer bytes on the wire. On the Mac's Wi-Fi, even 50 % stayed slower than HEVC, and falling back
  was correct (`docs/issues/mac-pyrowave-falls-back.md`).
- Step 5 done 2026-12-02: the guest's `/state` `remoteVideo` carries `scale=`, `fps=` and `fit="…"`,
  the reason the last change was made (`fit="PyroWave's frames were decoded 72 ms after their send:
  asking for 50% of the picture"` on Fedora).
- Step 4 done 2026-12-02: when the guest asks for fewer frames and no generator runs, it starts
  openSU's generator (Adaptive, up to the display's rate). "When the stream slows"
  (`remote.when-slowed`, "Generate frames" by default) lets the player keep it off. Proof on Fedora
  with the link capped at 15 Mbit/s: 49 % lost asked for 45 frames a second, the generator started
  at once ("pacing generating at real frame 15: base 44.96 fps, target 60.00 fps"), and it showed
  2053 frames for 1285 real ones. Still open: lateness on a hardware codec stepping the picture.
- Open: a macOS guest has no frame generation (`frame_gen` is built for Linux and Android only, so
  the Mac links `remote_frame_gen_none.cpp`); there the stream slows without filling the frames
  back in.
- A hardware codec's picture follows its rate, 2026-12-02: the host codes the largest of 100, 75
  and 50 % that gets 0.05 bits a pixel a frame (H.264 0.075), and a scale the guest asked for on
  PyroWave ends when a hardware codec takes over. Fedora, hidden host and guest, link capped at
  5 Mbit/s: HEVC started at the game's 1720x1080 (before, it kept PyroWave's 75 %), then coded
  1290x810 once the rate fell to 4.4 Mbit/s.
- The decode-bound guest, reproduced 2026-12-02 on the tablet (BKY-W09): it fell to 48 fps because
  the guest turned each decoded picture into RGBA on the CPU, not because MediaCodec fell behind
  ([tablet-decode-bound-by-rgba](../issues/tablet-decode-bound-by-rgba.md)). With that fixed it holds
  59.7 fps, so no decoder step is built; the rate and scale steps above still apply to it.
- The Mac at a 5 Mbit/s cap (cf2973b7, Roboquest): the upscaled 1440x900 looked soft but clean, its
  HUD text readable. But the size flipped between 960x600 and 1920x1200, since halving the frame
  rate doubled each frame's bits and every new size cost a key frame and lost frames. Fixed: the
  size follows the rate alone, at 0.04 bits a pixel a frame counted at 60 a second, and rises only
  with 25 % to spare. Fedora at 5 Mbit/s: one change to 1290x810 at 4.3 Mbit/s, which then held with
  no lossy step at 3.6 to 4.0 Mbit/s.
- Measured 2026-12-02 (Fedora, 1a5a6387, 5 Mbit/s cap, a temporary trace of each dropped frame):
  of 162 frames dropped after HEVC started, 158 were whole frames discarded while the decoder
  waited for a key frame, nearly all in the 3 s before the host came down from 14.2 to 4.0 Mbit/s.
  Once it had, 7 frames were dropped in 60 s (three losses, each mended by the next key frame), and
  the guest went from 45 frames a second back to all of them. A run before that went between 45 and
  30 with 64 frames decoded late; that didn't recur.
- The Mac at a 5 Mbit/s cap (1a5a6387, Roboquest menu, 66 s): no lossy step, no frame-rate ask,
  17 of 3911 frames dropped (482 the run before). The host rose 3.1, 3.5, 3.7, 3.8 Mbit/s, each
  window "the link kept up"; the picture stayed 960x600, below the 3.9 Mbit/s a 75 % picture needs.

## Later: adaptive frame generation on the guest (2026-12-19, Ally)

The player wants adaptive frame generation on the guest over the stream: whatever rate arrives,
dropped frames or a game that runs at a steady 30 fps on the host, the guest fills up to its own
display rate, turned on from the guest with nothing to change on the host. Today the guest fills
only when the stream's rate was lowered; a game that never reaches the display rate gets no
in-betweens.

2026-12-25: done. Rate, size and frame rate adapt together as designed, and the guest fills up to its display's rate by
itself (plan 65, whose macOS part is left there).
