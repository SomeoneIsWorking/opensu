---
id: 304
title: Building opensu-input-method alone needs every shell dependency
status: resolved
symptom: a build of only opensu-input-method still configures all of openSU, needing the Gamescope protocols and FrameGen prefixes and webkit2gtk, pipewire, libei, libavcodec, curl and the rest
state_items: []
tags: [build, keyboard, input-method]
created: 2026-12-15
updated: 2026-12-15
---

# Building opensu-input-method alone needs every shell dependency

Found 2026-12-15 by the opensu-os agent, whose image builds only the input method.

Cause: one CMake project with no cut between its products: the top-level `CMakeLists.txt` looks
up every dependency and prefix, and the input method linked `opensu::settings` (through it the
library, the network and secrets) to read one key.

Fix: `OPENSU_PRODUCT` (`shell` or `input-method`) and one cut, `opensu_shell_part()`, after which
a CMake file is the shell's: the shell's dependencies moved to `cmake/ShellDependencies.cmake`,
Wayland's to `cmake/Wayland.cmake`, the input method's folders first in `src/CMakeLists.txt`, and
the keyboard style read through `settings/keyboard_setting.*`. An `input-method` tree, configured
in the build image with only the SDL prefix, looked up SDL3, nlohmann/json, xkbcommon, Wayland,
fontconfig, harfbuzz and libpng (gpu2d's) and built `opensu-input-method`; its cache names no
SQLite, Vorbis, OpenSSL, libei, curl, WebKit, PipeWire, libavcodec, ZeroTier or Gamescope. gpu2d
still links libX11 for its own window code.
