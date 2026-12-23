---
id: 210
title: A started openSU sometimes never finds a paired one Avahi lists
status: resolved
created: 2026-12-03
updated: 2026-12-23
---

# A started openSU sometimes never finds a paired one Avahi lists

Found 2026-12-03 on the Ally (bazzite), while proving the ROMs page: openSU started at
19:29:07 and logged "listening for other openSUs" but never "found fedora"; `/state` said
`lanSeen: 0` minutes later, and ROMs on fedora said "that openSU is not on the LAN now".
`avahi-browse -tpr _opensu._tcp` on the Ally listed and resolved fedora at 192.168.1.107:7312
the whole time. fedora found bazzite at 19:29:08. Every earlier start that day found fedora within
0.3 s.

## Expected

A paired openSU Avahi lists is found, whenever either one started.

## First look (2026-12-03)

A failed `ResolveService` was logged only at debug and was never retried, so a lost
mDNS answer would leave the peer unfound until its announcement changes. The log
now says "Avahi lists <name>" for each `ItemNew` and warns when one does not resolve, so the next
occurrence tells the two apart. Six restarts on the Ally right after found fedora each time.

## Cause (2026-12-23)

Traced in the logs of both machines: Avahi answered `ResolveService` with "Timeout reached" 22 times
on Fedora and 3 times on the Ally, and `lan/dns_sd_avahi.cpp` never asked again, so that openSU
stayed unknown until its announcement changed.

Fixed: a service that did not resolve is kept and asked again after 5 seconds, then twice as long
each time up to 5 minutes, until it resolves or Avahi says it is gone.

Resolved 2026-12-23, shown with a stand-in Avahi on a private bus that times out twice and then
answers: this build asked again after 5 and then 10 seconds and found the peer. The build before the
fix, given the same bus, asked once and had not found it 29 seconds later.
