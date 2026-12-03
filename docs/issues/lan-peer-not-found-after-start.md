# A started Painted Wall sometimes never finds a paired one Avahi lists

Found 2026-12-03 on the Ally (bazzite), while proving the ROMs page: Painted Wall started at
19:29:07 and logged "listening for other Painted Walls" but never "found fedora"; `/state` said
`lanSeen: 0` minutes later, and ROMs on fedora said "that Painted Wall is not on the LAN now".
`avahi-browse -tpr _paintedwall._tcp` on the Ally listed and resolved fedora at 192.168.1.107:7312
the whole time. fedora found bazzite at 19:29:08. Every earlier start that day found fedora within
0.3 s.

## Expected

A paired Painted Wall Avahi lists is found, whenever either one started.

## Cause

Not traced yet.
