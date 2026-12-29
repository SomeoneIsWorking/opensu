---
id: 630
title: Remote play jumps to 170 ms for a few seconds, now and then
status: investigating
symptom: The latency of a stream to the Ally jumps to about 170 ms for a few seconds, then is good again, at what look like random times
state_items: []
tags: [remote-play, wifi, latency]
created: 2026-12-29
updated: 2026-12-29
---

# Remote play jumps to 170 ms for a few seconds, now and then

Reported 2026-12-29: Astro Bot streamed from the PC (wired) to the Ally (Wi-Fi).

## Seen in both logs

- Bursts of about 7 s at 15:55, 16:03, 16:08, 16:16, 16:26 and 16:27 UTC. 10 to 34% of the frames are lost or late, and a
  lower bitrate loses as much ("the link loses 33.6% at any rate"). Between them nothing is lost at 40 Mbit/s.
- The Ally's Wi-Fi (`mt7921e`, 5 GHz, power save off) ended a scan at 16:27:48, inside the last burst (16:27:46 to 16:27:50).
- The signal is -70 dBm. NetworkManager 1.58 gives wpa_supplicant `bgscan=simple:30:-70:86400`
  (`nm_supplicant_config_add_bgscan`): each time the signal falls under -70 it looks for other access points, on every
  channel, and the radio is away from the stream's channel meanwhile. A signal that hovers there does it at random.

After a burst the picture stays at a lower rate for about a minute (`the link kept up` only then), though the rate was not
the cause.
