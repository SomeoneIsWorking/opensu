---
id: 226
title: Remote play audio crackles
status: resolved
created: 2026-12-05
updated: 2026-12-23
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

## Where the host's samples went (2026-12-15, Fedora hosting Kirby & the Amazing Mirror in mGBA)

Cause: `src/stream/game_sound_pipewire.cpp` `GameSound::Sink` took the monitor in an ordinary
`pw_stream`, which PipeWire 1.6 runs as an async node on the session's own loop
(`node.loop.class=main`, `node.async=true`): a graph cycle that loop is not scheduled for is not
queued but skipped, so on a loaded host the sound was lost, not late. The host's own count shows it:
47729 frames a second over 150 s with 2 waits over 50 ms at load 20 to 24 (Baba Is You), and 33388
a second, 131 waits over 50 ms, with the `opensu-sound` thread held at nice 19 on a CPU two busy
loops shared for 60 s. More buffers on the link do not help (16 asked and given, same loss under
the same stall): a skipped cycle never reaches a buffer.

Fixed: the capture runs on PipeWire's real-time thread (`PW_STREAM_FLAG_RT_PROCESS`; the thread
is `data-loop.0`, `SCHED_RR`) and only copies each chunk, with its capture time, into a lock-free
ring of about 1.4 s; the session's loop is woken to code and send it. A stalled loop now delays
the sound and loses none until the ring is full, which the end-of-session line counts.

Shown, the Ally as guest over 5 GHz Wi-Fi, 120 s sessions, the host's line and the Ally's counts:

- every CPU busy with a loop at nice 0 for 60 s: before, the Ally's sound ran dry 20 times and
  dropped 17; after, 48002 frames a second, 0 waits over 50 ms, 0 chunks lost, and the Ally's
  sound ran dry 0 times and dropped 0.
- the `opensu-sound` thread starved as above for 60 s: 48003 frames a second, 0 chunks lost (33388
  before), 100 packets a second at the Ally with none lost. The starved sender still delays packets
  (gaps up to 323 ms), and the Ally then runs dry and drops what arrives late (29 and 29): delay,
  no longer loss.

Left: one Wi-Fi gap of about 130 ms still empties the Ally's 50 ms cushion, then the burst after it
overfills the 150 ms ceiling (dry and dropped in pairs, about 0.1 to 0.2 a second in sessions
with such gaps).

## The guest's queue (2026-12-16)

Cause: `src/audio/live_sound.cpp` `LiveSound::feed` held a fixed 50 ms and dropped everything past
150 ms, so each Wi-Fi gap longer than 50 ms ran it dry and the burst after it was dropped.

Fixed: `audio::LivePacing`, ported from the `remote-audio-pacing` branch (`1be8b71a`) with its
target rule replaced. The branch grew the hold by half at each dry and shortened it 10 ms each
steady 10 s, which forgot a gap that came every 20 s and ran dry again every few gaps. The hold now
is the longest gap between packets of the last two minutes plus 25 ms (a device pull), between 40
and 300 ms; while playing the rate stays within 1% of 1 to keep the queue there, which also takes
up the two clocks' drift; the queue is dropped only past four holds. `live_pacing_test` plays a
130 ms gap every 20 s for 5 minutes: dry once, dropped never. The session's line now reads `live
sound ran dry N times and dropped M times, holding T ms at the end; ... packets came p50 ...,
longest ... apart, K over 50 ms`, and each pause over 30 ms is logged.

Shown on the Ally (guest, its own openSU on fce8485c+, 5 GHz Wi-Fi) of Fedora hosting Kirby & the
Amazing Mirror in mGBA, 2026-12-16:

- 180 s on a calm link: `live sound ran dry 1 times and dropped 0 times, holding 49 ms at the end;
  17971 packets came p50 10 ms, p99 14 ms, p99.9 20 ms, longest 220 ms apart, 1 over 50 ms`. The
  one dry was the 220 ms pause 3.4 s in, as the stream opened; its burst was played, not dropped,
  and the hold came back down to 49 ms once that gap was two minutes old. The host took 48001
  frames a second.
- The host's openSU frozen for 130 ms (SIGSTOP) 34 s in: the guest logged a 133 ms pause at 3 s
  (the opening, dry once) and a 141 ms pause at 34.5 s that played through, holding 166 ms,
  neither dry nor dropped. mGBA crashed (SIGSEGV) 6 s after that freeze, which ended the session;
  freezing the host's whole process is not a real-world gap, and the crash is not followed up here.

## The player's sessions since (2026-12-17 to 2026-12-21)

The Ally's log of the player's own sessions from Fedora with this pacing: 22 minutes ran dry 6 times
and dropped nothing, 15 minutes ran dry once, 10 minutes never and 9 minutes 3 times, each a real
pause of the link of 66 to 222 ms, where the old queue emptied or was cleared several times a
minute. The player has reported no crackle in them.
