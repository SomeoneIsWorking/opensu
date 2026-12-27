---
id: 580
title: Zuma's Revenge stops at a cut-off "Can't find" box on the Mac
status: resolved
symptom: a black screen with a small white box reading only "Can't find", its button cut off at the lower edge
state_items: []
tags: [macos, wine]
created: 2026-12-26
updated: 2026-12-27
---

# Zuma's Revenge stops at a cut-off "Can't find" box on the Mac

Reported 2026-12-26 on the Mac (M2 MacBook Air) with a picture: openSU shows a black screen with a small box that says
"Can't find" and no more, the button under it cut off.

The game had just been installed from fedora (290 files) and ran under `wine-arm64-df571d4-fex-829c048` through
fumarole. The text is the game's own, "Can't find bass.dll.", its sound library, which is in the game's folder. Both
faults are the runner's (geproton-mac issues 16 and 17):

- `bass.dll` is packed, and its unpacker crashed: after a system call wrote beside the unpacker's code, FEX missed the
  code's next change and ran the old one. Fixed in the Wine fork, `474ae52`.
- The box: windows of 32-bit programs were made without their frame, and controls lost their font, so any message box came
  out too small. Fixed in the Wine fork, `f3389c0`.

On a local build of the runner, 2026-12-26, a hidden run of the game reaches its title screen, and a box with the same text
has its text and button whole. Both are in the release `wine-arm64-1f91ea0-fex-829c048`, installed on the Mac 2026-12-27.
