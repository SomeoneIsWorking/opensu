# Remote play audio crackles

Status: fix built, waiting for a session from the player's Mac.

The player, 2026-12-05 (Mac playing games streamed from Fedora's Painted Wall): "[quote removed]"
.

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

Seen on the guest (the player's Mac, 2026-12-05, `paintedwall.log`): every session ran dry and none
dropped: 365 times in about 1 min 45 s, 970 in about 3 min 30 s, 59 in 17 s, so the queue emptied 3 to
5 times a second.

Cause (`src/audio/live_sound.cpp`, `LiveSound::feed`): the queue held a fixed 50 ms and never more,
so every pause between packets longer than what was queued became silence, and after each it waited
for 50 ms more before playing. The pauses themselves are the Mac's network (suspected: Wi-Fi stalls
such as AWDL's channel hops), which the guest has to ride out.

Fix: `audio::LivePacing` (`src/audio/live_pacing.*`) decides the hold. It starts at 50 ms, grows by
half each time the queue runs dry (at most 300 ms), and shortens by 10 ms for each 10 s without
running dry (at least 40 ms). After running dry it holds until the target is filled. While playing
it keeps the queue near the target by playing up to 1% faster or slower
(`SDL_SetAudioStreamFrequencyRatio`), which also absorbs the two clocks' drift. It drops the queue
only past four targets (at least 500 ms). `tests/audio/live_pacing_test.cpp` plays packet traces
through a model of the output, including 120 ms stalls three times a second. They run dry only in the
first seconds, and the hold settles near 119 ms.

To check: the guest's log has each pause between packets of 30 ms or more ("[quote removed]"
) and, at the session's end, the dry and drop counts with the final hold and the gaps between
packets (p50, p99, p99.9, longest, how many over 50 ms). One session from the player's Mac gives both
the pause pattern, which confirms or rules out the suspect, and the dry count to compare with the
counts above, and the player listens.
