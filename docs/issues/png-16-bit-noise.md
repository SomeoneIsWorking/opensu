---
id: 427
title: A cover saved with 16 bits per channel is drawn as coloured noise
status: open
symptom: Tekken 3's cover in Wall is coloured noise with faint outlines of the picture
state_items: [S070]
tags: [artwork, gpu2d]
created: 2026-12-23
updated: 2026-12-23
---

# A cover saved with 16 bits per channel is drawn as coloured noise

Seen 2026-12-23 in a frame of Wall's library on the Ally: Tekken 3's cover, one more, and a strip at the foot of
Star Wars Episode I's. The files are sound: SteamGridDB's tall covers, PNG at 16 bits per channel.

Cause: SDL_image's `src/IMG_libpng.c` calls such a picture `SDL_PIXELFORMAT_RGB48` or `RGBA64`, whose samples are
in the machine's byte order, but leaves them in PNG's, high byte first: it never calls `png_set_swap`. gpu2d's
`src/image/decode.cpp` then keeps each sample's low byte. Shown with the installed libraries on Tekken 3's file:
the red 42 of a pixel arrives as the bytes 2A 10 read as 0x102A, and comes out as 16. The pin (`0891fc30`) and
SDL_image's main of 2026-12-23 both have it.

It is older than the styles. The tall covers they look for bring more such files.

Fix to build: `png_set_swap` for 16-bit pictures on a little-endian machine in SDL_image, from a fork pinned as
the SDL one is, and offered upstream once the user agrees.
