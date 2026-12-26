---
id: 580
title: Zuma's Revenge stops at a cut-off "Can't find" box on the Mac
status: investigating
symptom: a black screen with a small white box reading only "Can't find", its button cut off at the lower edge
state_items: []
tags: [macos, wine]
created: 2026-12-26
updated: 2026-12-26
---

# Zuma's Revenge stops at a cut-off "Can't find" box on the Mac

Reported 2026-12-26 on the Mac (M2 MacBook Air) with a picture: openSU shows a black screen with a small box that says
"Can't find" and no more, the button under it cut off.

The game had just been installed from fedora (290 files) and ran under `wine-arm64-df571d4-fex-829c048` through
fumarole. The game's program holds the text: "Can't find bass.dll.", its sound library. The file is in the game's folder,
so loading it is what fails. The box is also too small for its text and button.
