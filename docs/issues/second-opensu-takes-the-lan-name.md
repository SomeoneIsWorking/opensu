---
id: 306
title: A second openSU on the same home takes the LAN name and the family's remote play
status: open
symptom: while an agent's proof openSU ran on Fedora's real home, the Ally's request to stream Baba Is You reached it instead of the family's openSU, and the proof's scripted presses closed the game
state_items: []
tags: [lan, remote, mdns]
created: 2026-12-15
updated: 2026-12-15
---

# A second openSU on the same home takes the LAN name and the family's remote play

Seen 2026-12-15 21:45 (Fedora host, the Ally as guest): a nested proof openSU on the real home with
`OPENSU_LAN_PORT=7392` announced itself as "fedora"; the family's openSU, already running, was
renamed "fedora #2" by Avahi's conflict handling. The Ally's openSU asked "fedora" to stream Baba Is
You (21:45:53), the proof run started it and closed it 11 s later.

After the proof run ended, the family's openSU still announced "fedora #2" (checked 21:47), so the
name does not come back.

Expected: one openSU per home joins the LAN; a second one on the same home (same profile and peer
identity) neither announces nor hosts, and says so in its log. A name lost to a conflict is taken
back when the other announcer leaves.
