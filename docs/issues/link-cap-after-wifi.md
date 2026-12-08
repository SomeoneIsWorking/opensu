---
id: 148
title: The test link cap sits after the guest's Wi-Fi and drops its bunched arrivals
status: resolved
created: 2026-12-02
updated: 2026-12-02
---

# The test link cap sits after the guest's Wi-Fi and drops its bunched arrivals

Status: fixed 2026-12-02.

Seen 2026-12-02 by the Mac session (ce31758a host, Mac guest over Wi-Fi, `POST /remote/link`
5000000, about 97 s): each raise from 2.7 to 3.6 or 4.0 Mbit/s lost frames about 4 s later, and
1144 of 4222 frames were dropped. On Fedora's loopback the same cap held 4.2 Mbit/s with no lossy
step (4edeb597).

Cause: `stream::LinkCap` (`src/stream/link_cap.cpp`) queues datagrams in `GuestStream` as they
arrive, so on a Wi-Fi guest it sees the arrivals bunched by the Wi-Fi hop (aggregation and AWDL
stalls), and its 20 ms queue drops the bunch. A real slow link queues before that hop. So on a
Wi-Fi guest the cap measures the Wi-Fi's bunching as loss, and runs there say nothing about the
rate rules at that cap.

Expected: a capped run models a slow link in front of the guest's network, the same on a wired and
a Wi-Fi guest. Next: move the cap to the host's send side, behind the pacer, set from the guest's
`/remote/link` through the session.

Fix: the guest sends the cap to its host (`PacketKind::LinkCap`, three times), and `HostStream`
queues every datagram it seals through `stream::LinkCap`, drained by its pacer thread; with no cap
set it sends as before. Fedora, hidden host and guest at 5 Mbit/s: the host logged "a test run caps
what this host sends at 5.0 Mbit/s", HEVC fell from 20.3 to 4.2 Mbit/s and held there, and the
guest dropped 205 frames.
