---
id: 592
title: Remote play on the Ally is only good in Balanced+, and the Ally runs too hot
status: investigating
symptom: Expedition 33 streamed from the Fedora PC to the ROG Ally plays badly below Balanced+ and heats the Ally
created: 2026-12-27
updated: 2026-12-27
---

# Remote play on the Ally is only good in Balanced+, and the Ally runs too hot

Reported by the player 2026-12-27, Clair Obscur: Expedition 33 played on the ROG Ally from the Fedora PC
(0.7.2-1033): the streaming performs badly, it needs the Balanced+ power profile to be good, and the Ally gets too hot.

Battery and heat records of the same device: [386](ally-battery-drains-fast-streaming.md),
[497](ally-too-hot-above-balanced.md).

## Read from both logs and the Ally's sensors, 2026-12-27, the game still running

- The Ally generated frames for the whole stream: `framegen.preset` is `adaptive-2` at its Global layer, so a stream that
  came at 60 a second was made into 120 with Lossless at 1920x1080 on the Ally's own graphics chip.
- The Warmest limit held Balanced+ to 15 to 21 W for most of the session.
- After the player went back to Balanced: openSU alone takes 74% of the graphics chip (`drm-engine-gfx` of its process,
  over 6 and 8 s) and 17% of the video engine; the whole chip draws 12 to 16 W at 68 to 71 °C.
- The link lost 42 to 44% "at any rate" three times in the first minutes, and the host coded at 6 to 14 Mbit/s at times;
  from 13:23 it kept up at 40 Mbit/s. The Wi-Fi signal was -67 dBm.

## Defect found: turning frame generation off does nothing until the next stream

The player set `framegen.preset` to off for this game at 13:42:47. The log shows generation going on after that (last
state at 13:43:27, "generating"), nothing says that it stopped, and the 74% above were measured later.

Cause: `src/app/remote_play.cpp` resolves `generation_` once, where the host's offer is answered, and nothing follows the
setting afterwards. `docs/plans/remote-frame-generation.md` has it follow every change.

Told by the player later the same day: turning it off is to work in the stream that is running, and generating frames
should not take this much power in the first place.

The stream's own counters by then: 127128 real frames in; 186902 pictures shown, 107234 of them generated and so 79668
real; 61499 outputs dropped by the pacer. `generated` counts the generated ones shown (`PacedFrames::summary`), so about
47460 of the drops are real frames and about 14000 generated ones: some 12% of the generated frames were wasted, not
more than half as first written here. `ready-need` was 21.2 ms where a real frame comes every 16.7, and 41 ms passed from
decoded to submitted.

## Next

- `RemotePlay` follows the game's frame generation while it streams: off lets the generator go, a new value opens it again.
- Measure the Ally's draw and graphics load with generation off, on the same stream, to know what decoding, scaling and
  showing cost by themselves. Not known yet, so generation is the likely main cost, not the proven one.
- Then decide whether a stream should follow the Global frame generation on a handheld at all: the player's call.
