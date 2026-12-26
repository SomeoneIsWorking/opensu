---
id: 427
title: A cover saved with 16 bits per channel is drawn as coloured noise
status: resolved
symptom: Tekken 3's cover in Wall is coloured noise with faint outlines of the picture
state_items: [S070]
tags: [artwork, gpu2d]
created: 2026-12-23
updated: 2026-12-23
---

# A cover saved with 16 bits per channel is drawn as coloured noise

Seen 2026-12-23 in a frame of Wall's library on the Ally: Tekken 3's cover, one more, and a strip at the foot of
Star Wars Episode I's. The files are sound: SteamGridDB's tall covers, PNG at 16 bits per channel.

Cause: SDL_image's `src/IMG_libpng.c` calls such a picture `SDL_PIXELFORMAT_RGB48` or `RGBA64`, whose samples are in
the machine's byte order, and PNG stores them high byte first. It swapped the ones with transparency (`RGBA64`) and
not the ones without, so gpu2d's `src/image/decode.cpp` kept each sample's low byte. On Tekken 3's file the red 42 of
a pixel arrives as the bytes 2A 10 read as 0x102A, and comes out as 16.

Beside it, in the pin before (`0891fc30`): a grey picture of 16 bits was read into a surface of 8, past its end. A
cover from the network could write over openSU's memory. Upstream fixed that in 3.4.10 (1e5d18617, 2026-11-23).

Fix: SDL_image is pinned to a fork of 3.4.10 (`SomeoneIsWorking/SDL_image`, `opensu/release-3.4.10`, fda095f4) in
which libpng swaps every 16-bit picture. Upstream's main of 2026-12-23 still lacks it; offering it there waits for the
user's word. `cover_formats_test` holds a cover of each kind.

2026-12-27: only Linux builds that fork, so the Mac still showed the noise. gpu2d now reads PNGs itself (588).
