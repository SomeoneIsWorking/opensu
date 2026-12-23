---
id: 503
title: openSU does not build for Android since a shader's parameters are read
status: resolved
created: 2026-12-23
updated: 2026-12-23
---

# openSU does not build for Android since a shader's parameters are read

Seen 2026-12-23 building for arm64-v8a: `src/settings/shader_parameters.cpp` fails with "call to deleted function
'from_chars'". No APK could be made from main since `62bdb2f81`.

Cause: `takeNumber` read a float with `std::from_chars`, which the Android NDK's C++ library does not have.

Fix: it reads it with `lucent::text::from_chars_real`, as openSU's other real numbers are read.
