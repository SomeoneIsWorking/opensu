---
id: 676
title: Damaged ROMs are listed as games
status: investigating
symptom: The Ally lists Toy Story Racer, a disc image of 190 KB cut off from 139 MB, as an installed game
state_items: []
tags: [roms, library]
created: 2026-12-31
updated: 2026-12-31
---

# Damaged ROMs are listed as games

Reported 2026-12-31 on the Ally: the library shows a game the player does not have. The player expects damaged ROMs to be left out by a checksum,
and had asked for that before; [177](psx-library-lists-incomplete-downloads.md) built only a check for holes, and no record named a checksum.

## Found

`~/ROM/PSX CHD` holds 65 files with data. 15 start blank and 16 end before the block map their own header points to: copies of unfinished
downloads. A copy has no holes, so `FileTree::node` took them as whole.

## Done

`rom_tree.cpp:cutOff` marks both kinds as unwritten, so they are no games. Test: `roms`.

## Left

A file damaged in its middle still passes. Wanted: each file is read whole once, in the background, and checked against the checksums it carries
(a CHD's blocks and its SHA-1, a zip's CRC-32), the verdict kept until the file's size or time changes, and a damaged one left out.
