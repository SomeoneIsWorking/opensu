---
id: 524
title: The AppImage no longer builds, since Ubuntu 24.04 does not know the kernel's grip buttons
status: resolved
symptom: "tools.package appimage build stops in pad_translator.cpp with use of undeclared identifier BTN_GRIPR"
state_items: []
tags: [release, linux, pads]
created: 2026-12-24
updated: 2026-12-24
---

# The AppImage no longer builds, since Ubuntu 24.04 does not know the kernel's grip buttons

Found on 2026-12-24 while trying the packaged fumarole (523). The AppImage is built in an Ubuntu 24.04 container for its
glibc, and `gamepad/pad_translator.cpp` names `BTN_GRIPL` to `BTN_GRIPR2`, which newer kernels' headers have and 24.04's
do not. Fedora's do, so neither the build here nor the Ally's showed it.

Fix: `pad_translator.hpp` holds the four numbers itself, for the translator and its test; they are the kernel's fixed
interface.

Shown on 2026-12-24: the whole AppImage builds, and its smoke run passes on Fedora 44 and Ubuntu 24.04.
