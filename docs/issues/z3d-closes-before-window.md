---
id: 207
title: Zelda3D: Revamped closes before it shows a window on the Ally
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# Zelda3D: Revamped closes before it shows a window on the Ally

Reported 2026-12-03 (ROG Ally, 70bb286f), a photo of its details page (File
`/home/bazzite/Games/z3d/z3d`) with the toast "Zelda3D: Revamped closed before it showed a window"
and "😞".

## Observed

Each Play (12:50:25, 12:50:38 UTC) starts `/home/bazzite/Games/z3d/z3d`, which logs
`[z3d:error] .../Games/z3d/user/Azahar/load/mods/0004000000033500/z3d-options.json: an option wants
id, label, category and default` and exits within a second.

## Cause

z3d's, not Painted Wall's: the z3d build put in `~/Games/z3d/bin` at 15:16 local (built 12:18) wants
a `category` on each option, and the mod folder in its user data is from 2026-11-14, written by an
older z3d, with none. Sent to the zelda3d-revamp session (owner of z3d) the same day.

## Fixed in z3d (2026-12-03)

z3d-mods 718945c, installed on the Ally at ~/Games/z3d (18:52 local): the picker reads an options
manifest only for a ready set, so the 2026-11-14 set shows Update for Ocarina of Time 3D instead of
ending z3d; A remakes it. Its user folder was backed up to ~/Games/z3d-backups first.
