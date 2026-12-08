---
id: 146
title: A hardware codec's rate saws at the link's ceiling and drops frames there
status: resolved
created: 2026-12-02
updated: 2026-12-02
---

# A hardware codec's rate saws at the link's ceiling and drops frames there

Status: fixed 2026-12-02.

Seen 2026-12-02 by the Mac session (MacBook Air M2 guest, host 046335b8 on Fedora, hidden run,
link capped at 15 Mbit/s, Roboquest on HEVC, about 90 s). The host's rate went 9.4, 11.6, 13.9,
10.4 (lost), 13.9, 15.0, 11.2 (lost), 13.3, 14.7, 11.0 (lost): each raise to 14 or 15 Mbit/s was
followed a few seconds later by a lossy step down. The guest dropped 732 of about 4300 frames, and
one window lost 61 % (01:15:58, as the host stepped down to 10.4).

Expected: once a probe has found where the link is full, the rate settles under it with room for
the link's own wobble, instead of returning to the edge every 10 s.

Owner: `src/stream/link_rate.cpp` `LinkRate::judge`. A raise of 35 % reaches the failed probe's
delivered rate (the most the link carried, not what it carries without loss), and a loss takes it
down a quarter. Not yet decided: how far under that rate a raise stops, measured against the
loss it leaves on this link.

Fix: the ceiling is the most any failed probe saw delivered since the last one passed (one probe's
reading runs a few Mbit/s under the link's rate), and a raise stops at 85 % of it. On the Mac's run,
13.3 Mbit/s held and 13.9 lost frames, with probes delivering up to 15. Hidden host and guest on
Fedora at a 15 Mbit/s cap for 70 s: the host settled at 12.4 Mbit/s after its first failed probe,
with no lossy step after that. The guest dropped 66 of about 4300 frames (395 in the run before the
change, most of them as the codec changed over) and never asked for fewer frames.

Mac check, 2026-12-02 (host e468e46b, 15 Mbit/s cap, Roboquest, about 87 s): the host went 9.4,
10.4, 11.2 with no lossy step at all, its failed probes delivering at most 13. The guest dropped 47
of 4917 frames (732 before). It asked for 45 frames a second once, on a Wi-Fi blip with no host
loss, and took that back within 30 s.

Mac check with the cap on the host's send side, 2026-12-02 (a8b5aed0, 5 Mbit/s): 3.6 and 4.0 Mbit/s
held, and each raise to 4.3 (86 %, from probes delivering just over 5) lost frames a few seconds
later. A frame's burst is a larger part of a slow link's queue, so the share is now 80 %: 4.0 at
5 Mbit/s, 12 at 15.

Without PyroWave on both ends no probe runs, so nothing set the ceiling and the saw came back
(Fedora, 5 Mbit/s: 4.0, 5.4 lost, 4.0, ...). A lossy window in which the hardware codec sent at
least 90 % of its plan now sets it too, from what arrived, and a ceiling not found again for a
minute lapses so a faster link is tried. `stream_test` `aFilledLinkBoundsRaisesWithoutProbes`:
HEVC alone on 5 Mbit/s goes 5.3 lost, 4.0 held for a minute, one try at 5.4, back to 4.1. Fedora
at 5 Mbit/s for 80 s: the host held 4.0 Mbit/s with no lossy step after the first.
