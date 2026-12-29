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
- Two more scans, watched as they happened, ended at 16:28:26 and 16:29:02; the host's log has bursts from 16:28:22 to
  16:28:26 (30.9% lost) and from 16:28:59 to 16:29:02 (42.8% lost). Over ten minutes two more, at 16:34:33 and 16:37:22, met
  the bursts there. Five scans seen, five bursts, neither without the other.
- The signal is -70 dBm. NetworkManager 1.58 gives wpa_supplicant `bgscan=simple:30:-70:86400`
  (`nm_supplicant_config_add_bgscan`): each time the signal falls under -70 it looks for other access points, on every
  channel, and the radio is away from the stream's channel meanwhile. A signal that hovers there does it at random.

After a burst the picture stays at a lower rate for about a minute (`the link kept up` only then), though the rate was not
the cause.

## Fix (built with its tests passing 2026-12-29, not yet seen on a stream)

The player asked for no scans while a game streams.

- wpa_supplicant takes a new `bgscan` for the network in use without leaving it (`Network.Properties`, root only). The root
  helper's `wifi-scans off` gives it a rule that never looks and keeps the old one in `/run/opensu-wifi-scans`; `on` puts it back.
- `app::LinkKeeper` holds them while a game streams from or to this device.
- The helper changed, so it has to be allowed once more: Settings › Devices › Wi-Fi › Keep Wi-Fi steady during remote play.

To check on the Ally: `LastScan` of NetworkManager's device stays the same through a stream at -70 dBm, and no burst comes.

Left: openSU OS could carry the helper, so nobody has to allow it. The rate after a burst that a lower rate did not cure.
