---
id: 596
title: Donkey Kong Country Returns HD crashes in Country-Box on the Ally
status: open
symptom: Returns HD, run by Country-Box on the Ally itself, crashes
created: 2026-12-27
updated: 2026-12-27
---

# Donkey Kong Country Returns HD crashes in Country-Box on the Ally

Reported by the player 2026-12-27: Country-Box running on the Ally crashed with Returns HD. It is not about the remote
play sessions Fedora hosted that day, which the player ended.

Both runs that day (15:00:54 and 15:02:58) end in `FATAL: movie: openh264 decoder initialisation`, at the first
H.264 movie.

Cause: Country-Box's `core/runtime/ov_movie.c:h264_lib` accepts any `libopenh264.so.8` that has the two entry points.
The Ally's is Fedora's `noopenh264`, a stand-in that decodes nothing, so the check before the game starts passes and
`h264_open` fails at the first movie. Fedora has the real `openh264`, where Returns HD ran on 2026-12-25.

Done 2026-12-27: Country-Box 100d43f takes only a library whose decoder initialises; a check of the shipping functions
refuses the Ally's stand-in and takes Fedora's and Cisco's builds. It is not in a release yet. On the Ally, Cisco's
2.6.0 build is beside both games' programs, where the installed Country-Box looks first.

The player's own run on the Ally at 15:23 opened and configured the H.264 decoder where both earlier runs ended, and went
on.

Left: a video seen playing to its end on the Ally, and Prepare getting the codec on Linux as it does on Windows.
