---
id: 226
title: Remote play audio crackles
status: open
created: 2026-12-05
updated: 2026-12-15
---

# Remote play audio crackles

The player, 2026-12-05 (Mac playing games streamed from Fedora's openSU): heavy audio crackle while
streaming.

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

A fix, `audio::LivePacing` (a hold that grows when the queue runs dry and a rate that tracks it),
waits unproven on the `remote-audio-pacing` branch (`1be8b71a`, 2026-12-06). With Mac work
abandoned, the guest to reproduce on is the ROG Ally.

Reported again 2026-12-15 (Fedora): remote play's sound crackled even while the picture was mostly
fine.

## Reproduced (2026-12-15, the Ally as guest over 5 GHz Wi-Fi, Fedora hosting Baba Is You)

The Ally's live sound ran dry 143 times in 69 s and 959 times in 464 s in two sessions at 17:50Z,
133 times in 154 s and 138 times (with 15 drops) in 160 s in two traced ones at 18:35Z and 18:39Z:
about one gap a second. Traced with `LUCENT_DEBUG=soundtrace` (each feed's time since the last and
the queue then) and the guest's `remoteAudio` counts every 10 s:

- The Ally's device takes 1024 frames (21.3 ms) at 48 kHz a pull; packets come 10.6 ms apart at
  the median, 23 ms at the 99th percentile; 6 of 14931 gaps passed 50 ms. While playing, the queue
  sat at 27 ms median, 0.7 ms at the 1st percentile.
- A dry feed came 18.6 ms after the one before at the median, with 10.7 ms queued at that one: not
  after a stall, the device's 21 ms pull simply outran a shallow queue.
- No packet was lost on the wire (`lost=0` all session), but the host sent 89 to 100 a second, 96
  on average, against the 100 that 48 kHz in 480-frame packets needs; the feed count fell to about
  95 a second once the game's picture streamed. The guest's device plays 100 a second's worth, so
  its queue empties a few percent a second, and each dry refills a 50 ms cushion of silence: the
  dry count times 50 ms matches the shortfall.

So the crackle is the host sending fewer samples than real time (the capture of the game's sink
missing some of it, on a host whose load average was 30 to 50) and a guest that cannot absorb
any rate difference. Fedora's own capture is not yet measured: `pw-top` during one run showed
openSU's node with thousands of errors, but on another agent's openSU, not this one.
Next: count the host's captured frames against its clock to confirm where the samples go, then fix
the owner (the host's capture or, as `remote-audio-pacing` proposes, a guest that resamples to its
queue).
