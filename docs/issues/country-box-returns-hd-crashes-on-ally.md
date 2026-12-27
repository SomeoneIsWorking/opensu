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

Next: `h264_lib` takes only a library whose decoder initialises, and Country-Box on Linux gets Cisco's build as it
does on Windows.
