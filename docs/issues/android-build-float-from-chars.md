---
id: 503
title: openSU does not build for Android
status: resolved
created: 2026-12-23
updated: 2026-12-23
---

# openSU does not build for Android

Seen 2026-12-23 building for arm64-v8a: `src/settings/shader_parameters.cpp` fails with "call to deleted function
'from_chars'". No APK could be made from main since `62bdb2f81`.

Cause: `takeNumber` read a float with `std::from_chars`, which the Android NDK's C++ library does not have.

Fix: it reads it with `lucent::text::from_chars_real`, as openSU's other real numbers are read.

Next stop, the link of `libmain.so`: `host::governedWatts`, `cooledWatts` and `profileWatts` undefined since
`4c37520f8` and `7e8231b7f`. `app/power_control.cpp`, built everywhere, calls sums that lie in `opensu_host`, which is
built on Linux only; Windows and macOS link the same way.

Fix: the sums are a library of their own, `opensu_power_limits` (`src/host/power_governor.*`, `profileWatts` with
them), which every system builds.

Shown 2026-12-23: `libmain.so`, `libopensu-retro.so` and `opensu-framegen-pairs` link for arm64-v8a. Windows and
macOS were not built.
