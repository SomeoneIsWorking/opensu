# A hardware codec's rate saws at the link's ceiling and drops frames there

Status: open.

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
