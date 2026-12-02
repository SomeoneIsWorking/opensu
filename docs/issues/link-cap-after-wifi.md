# The test link cap sits after the guest's Wi-Fi and drops its bunched arrivals

Status: open.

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
