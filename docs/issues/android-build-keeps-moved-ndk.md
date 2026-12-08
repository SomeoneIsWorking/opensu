---
id: 151
title: The Android build keeps a build tree configured against an NDK that moved
status: resolved
created: 2026-12-02
updated: 2026-12-02
---

# The Android build keeps a build tree configured against an NDK that moved

Status: fixed 2026-12-02: `cmake.missing_tools` and the toolchain file and find roots in `DEPENDENCY_ROOTS` start such a tree afresh, for `tools.check` and the Android build alike.

Seen 2026-12-02 on Fedora: `tools.package.android build` failed configuring
`build/android/arm64-v8a`. Its cache still named the NDK at `/mnt/Boy/Android/sdk/ndk/28.2.13676358`
from before the NDK moved to `~/.local/share/android/ndk`, and CMake kept the old compiler paths
although the new toolchain file was passed.

Expected: a tree whose toolchain file or package roots changed is configured afresh, as
`tools.check` does for a Linux tree whose prefixes moved (`cmake.moved_roots`).
