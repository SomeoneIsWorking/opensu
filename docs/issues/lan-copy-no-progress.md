---
id: 172
title: Copying a game from another device shows no progress and cannot be stopped
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# Copying a game from another device shows no progress and cannot be stopped

Reported 2026-12-03 (ROG Ally, Roboquest's details page copying from fedora): copying from another
device shows no progress in Downloads and no stop or cancel, and keeps going from 1% to Checking and
back to 1%; the player is tired of half-finished features.

Status: fixed 2026-12-03.

Cause: `lan/rom_shelf.cpp:RomShelf::factsOf` answered every file's first ask with no hash and left
it to the hashing thread, so `lan/rom_import.cpp:RomImport::fetchFile` set Checking and polled
every 500 ms on each file; Celeste's 1259 files took about 0.5 s each, flipping between its percent
and Checking. Copies were never fed to the Downloads board, and each press of Copy to this device
started the copy again.

Fix: files up to 16 MiB are hashed when first asked about, and Checking shows only while the host
still hashes a large file. Every import is a Downloads row ("From <host>", bytes over the whole
game) with Cancel, which drops the import and deletes what an install copy placed. A second press
while a copy runs opens Downloads.

Shown on the Ally from fedora: Celeste (1.2 GB, 1259 files) copied in 63 s at a steady rate with
its Downloads row, then taken over by Steam; a second press opened Downloads. Zuma Deluxe cancelled
at 58% from that row left no folder and no part files.

- Downloads lists no progress for the copy.
- There is no stop or cancel.
- It reads 1%, then Checking, then 1% again, over and over.
