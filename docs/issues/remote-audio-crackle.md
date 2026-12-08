---
id: 226
title: Remote play audio crackles
status: open
created: 2026-12-05
updated: 2026-12-05
---

# Remote play audio crackles

The player, 2026-12-05 (Mac playing games streamed from Fedora's Painted Wall): streaming has heavy
audio crackle.

Seen on the host (Fedora, 2026-12-05): the game's sound streamed every session with no error. The
host's load average was about 20 (other agents' builds), and each session went from PyroWave to HEVC
about 12 s in ("the guest stopped decoding it").

Suspects in the guest's `audio::LiveSound::feed`, each an audible gap or jump, not yet confirmed
against the guest's "live sound ran dry N times and dropped M times" line:

- Running dry is noticed only at the next packet, after the gap played; it then waits for a 50 ms
  cushion, so every late packet becomes 50 ms or more of silence.
- Past 150 ms queued, the whole queue is cleared, a jump in the waveform, then the cushion again.
- The host's capture clock and the guest's output clock drift apart and nothing resamples, so the
  queue creeps until it runs dry or is cleared, over and over.
