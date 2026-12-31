---
id: 677
title: Damaged ROMs are found by checksum
status: in-progress
created: 2026-12-31
---

# Damaged ROMs are found by checksum

Asked 2026-12-31 on the Ally, and before that without a record: a ROM whose data does not match its checksum is left out of the library.
[676](../issues/damaged-roms-are-listed.md) leaves out what its size and first bytes give away; this reads the whole file.

## Design

- One owner, `library::roms::RomChecks`: a file's path to its size, time and verdict (unchecked, whole, damaged), kept under the cache. A
  changed size or time makes it unchecked again.
- What a file carries is what it is checked against: each block's CRC in a CHD, each entry's CRC-32 in a zip. A file with no checksum of its own
  (ISO, BIN, a cartridge dump) stays unchecked and listed.
- CHDs are read with libchdr (BSD-3-Clause), built once like the other third-party libraries.
- One low-priority thread, one file at a time, only at home with no game running and on mains power. It stops when a game starts and goes on later.
- A damaged file is no game for the scan. Settings › Library says how many files were left out and names them, so nothing disappears in silence.
- No file is ever changed or deleted.

## Proof

A small CHD and zip with one byte changed in the middle are left out, and whole again once the byte is back. On the Ally the verdicts agree with
`chdman verify` over the same discs.

## Progress

Built and installed 2026-12-31 (0.7.2-1340). The Ally checked its 71 files in about 45 minutes beside other work: 38 whole, 33 damaged, the same as
`chdman verify` for all 66 CHDs. Left: a look at the list in Settings › Library.
