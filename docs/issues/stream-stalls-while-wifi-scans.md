---
id: 630
title: Remote play jumps to 170 ms for a few seconds, now and then
status: investigating
symptom: The latency of a stream to the Ally jumps to about 170 ms for a few seconds, then is good again, at what look like random times
state_items: []
tags: [remote-play, wifi, latency]
created: 2026-12-29
updated: 2026-12-31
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

## 2026-12-31: again, with Astro Bot from the PC to the Ally

The player found the stream lagging. Read from both logs, 18:47 to 19:40:

- **The scans were never held.** The Ally has the root helper of 23 December, which does not know `wifi-scans`, and nobody was asked to
  allow the new one: the row stands in Settings › Devices › Wi-Fi only. `bgscan` was still `simple:30:-70:86400`, the signal -69 dBm, and
  `LastScan` lay beside a burst. In a burst the sound pauses some 160 ms every 250 ms, the radio's hops from channel to channel.
- **The lag after a burst was openSU's own.** `GuestFit` took the 5 s burst for a slow link and asked for 30 frames a second. The next window
  was calm because the burst was over, so the step counted as a cure. The way back took 3 calm windows a step, then 6, 12 and 24, as each
  later burst counted against the raise before it, however long that had held. For those minutes `RemotePlay::fillSlowed` generated up
  to three frames between two: the Ally's GPU had the first ready only after 33.9 ms, and `show` was 52 ms, `total` 69 ms.
- Not the cause: a queue that never drains (`wait` was 0.06 ms), nor the host's Gamescope at 3840 x 2160: the game sees 1920 x 1080 and
  Gamescope streams that size since the start. What its headless output costs at the larger size is not measured.

Fix, written 2026-12-31: the first calm window after a burst asks for all frames again; a raise that held is no longer held against; the
generator fills in only for a link that is really slow, one frame between two; Stream priority acts on a running stream.

- **The host's hidden screen stays at 3840x2160, which costs no drawing.** Gamescope's `HeadlessBackend` presents nothing (`Present` returns
  at once), so a frame is composed only for the stream, at the guest's 1920x1080, which is also the size the game sees. Read from the code
  and the logs, not measured.

Built and installed on both the same evening; no stream has been seen with it yet.

## 2026-12-31: no option for it

Asked by the player: the Wi-Fi is held during a stream without any option. The row in Settings and the card that names it go. On openSU OS
the image carries the helper that belongs to its openSU. Elsewhere an outdated helper is replaced through the one password question
openSU has for its helper, asked once at a fitting moment.

Refined by the player shortly after: an on/off may stay among the advanced streaming settings, on by default and working untouched; not in the
Wi-Fi list, and no card. The same evening the helper of cb92681fb was put on the Ally; its `wifi-scans off` and `on` work there.

Done so: `Settings::steadyWifi`, on by default, is the only switch (Settings › Network › Streaming › Advanced). The helper of openSU's own version
is taken from `/usr/local/libexec` or, on openSU OS, from the image's `/usr/libexec`. Where neither has it, openSU asks to install it once
for each version of the helper, at home after a stream over Wi-Fi went without it (`ShellApp::offerRootHelper`).

Left: a stream seen with it; the image that carries the helper (openSU OS).
