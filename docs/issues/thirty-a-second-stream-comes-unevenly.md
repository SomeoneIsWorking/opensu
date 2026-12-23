---
id: 480
title: A 60 fps game streamed at 30 a second can come in uneven steps
status: open
symptom: with the stream rate set to 30, real frames reach the guest 17, 33 and 50 ms apart, so generated motion is uneven
created: 2026-12-23
updated: 2026-12-23
---

# A 60 fps game streamed at 30 a second can come in uneven steps

Found 2026-12-23 on Fedora while proving the vblank times (74): vkcube at 60 fps on a hidden host, `remote.stream-rate`
30, the guest on the same PC. In one run frames came 33 ms apart; in the next, for about 20 seconds, they came 17, 33
and 50 ms apart by turns, and the in-betweens were spread over t 0.1 to 0.9 to match. The PC was building other
projects in both.

Not traced: whether the host's choice of every second capture, the capture's own times or the busy PC makes it.

Seen again 2026-12-23 in a minute at 30 a second (issue 500's runs): the sends came 16, 33 and 50 ms apart in spells
while other work loaded the PC, and 32 to 34 ms apart otherwise. Whether the load is the cause is not traced.
