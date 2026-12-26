---
id: 588
title: Covers of 16 bits per channel are still coloured noise on the Mac
status: resolved
created: 2026-12-27
updated: 2026-12-27
---

# Covers of 16 bits per channel are still coloured noise on the Mac

Reported on 2026-12-27 with a picture of Wall: the covers of Lies of P and Tekken 8 are coloured noise in which the
picture is only faintly there, while those around them are right. Most likely the Mac's build.

The same look as 427, whose fix is in the SDL_image fork, and only Linux builds that one.

Cause: gpu2d's `src/image/decode.cpp` left PNGs to whichever SDL_image is linked. Upstream's (3.4.8 here, and 3.4.10)
gives a PNG of 16 bits per channel without transparency in the file's byte order while naming the machine's, so the
low bytes were shown. 427 fixed that in the fork only Linux builds; the Mac's comes from vcpkg, Windows' and Android's
from upstream too, so 0.7.2 has it there, and no change since brought it. The covers are SteamGridDB's tall ones and the
stores' wide ones.

Fix: gpu2d reads every PNG itself through libpng (`src/image/png_decoder.cpp`, gpu2d 5e6e9ef701f2d0bbd16da3b28d36e462d9ab1da7), so all systems show the same.
JPEG and WebP stay SDL_image's. Its `image_test` makes a PNG of every depth, colour type, transparency and
interlacing and compares each pixel; the reader before fails it on a grey one of 1 bit already.

Checked on this machine over its 3,038 cached PNGs: with upstream's SDL_image five covers came out as noise and the new
reader shows them right, and against the fork every picture is identical, in slightly less time. On the Ally eight files
are of that kind, Lies of P's among them. JPEGs of three channels, grey and CMYK, progressive too, match Pillow's.

The cache keeps a cover as it was downloaded and decodes it for each run, so a spoilt cover is right at the first start
of a build with the fix. One thing is made from a decoded cover and kept: a game's icon in the Mac's Applications,
which adding the game again makes anew.

Lies of P's own cover (600x900, 16 bits, from the Ally's cache) comes out of upstream's reader as the very noise of the
reported picture and out of the new one right. The Mac has not been looked at.
