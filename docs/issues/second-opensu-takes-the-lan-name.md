---
id: 306
title: A second openSU on the same home takes the LAN name and the family's remote play
status: resolved
symptom: while an agent's proof openSU ran on Fedora's real home, the Ally's request to stream Baba Is You reached it instead of the family's openSU, and the proof's scripted presses closed the game
state_items: []
tags: [lan, remote, mdns]
created: 2026-12-15
updated: 2026-12-15
---

# A second openSU on the same home takes the LAN name and the family's remote play

Seen 2026-12-15 21:45 (Fedora host, the Ally as guest): a nested proof openSU on the real home with
`OPENSU_LAN_PORT=7392` announced itself as "fedora"; the family's openSU, already running, was
renamed "fedora #2" by Avahi's conflict handling. The Ally's openSU, driven by another agent's remote-play test (not a person), asked "fedora" to stream Baba Is
You (21:45:53), the proof run started it and closed it 11 s later.

After the proof run ended, the family's openSU still announced "fedora #2" (checked 21:47), so the
name does not come back.

Expected: one openSU per home joins the LAN; a second one on the same home (same profile and peer
identity) neither announces nor hosts, and says so in its log. A name lost to a conflict is taken
back when the other announcer leaves.

## Cause

- `lan::LanNode` joined the LAN in every openSU that had LAN on. The shell's own instance lock
  (`main.cpp`) lets hidden and nested runs through, and a hidden run copies the player's `lan.json`,
  so a proof run announced, listened and hosted under the family's own peer id.
- `dns_sd_avahi.cpp` took Avahi's next name on a clash ("fedora #2") and never looked back, so the
  family's openSU kept that name after the other announcer left.

## Fixed

- `LanNode` holds `lan.lock` beside the player's own `lan.json` (`PlayerFiles::lanLockFile`, the
  same for a hidden run's copy) through `fileio::InstanceLock`. Another openSU on that profile
  neither listens, announces nor syncs saves; its log says "not joining the LAN: another openSU
  with this profile is on the LAN", and Settings › LAN shows the same problem.
- When the browser reports the service holding this one's own name gone (`ItemRemove`), the Avahi
  backend resets its entry group and announces under its own name again.

## Shown (2026-12-15, Fedora's real LAN, `scratch/lan306/prove.py`, throwaway profiles named Proof306)

- Two hidden openSUs on one profile: the first logged "announced as Proof306"; the second logged
  "not joining the LAN: another openSU with this profile is on the LAN", and `avahi-browse` listed
  `Proof306` alone (before the fix it listed `Proof306` and `Proof306 #2`).
- Two openSUs on different profiles with one name: the second announced as `Proof306 #2`; 6 s after
  the first quit it logged "Proof306 is free on the LAN again; announcing as it", and `avahi-browse`
  listed `Proof306` alone, now the second.

Not yet installed for the family on Fedora or the Ally.
