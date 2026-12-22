---
id: 420
title: On Windows, openSU may not open files under a user folder with letters outside the code page
status: open
symptom: A Windows user whose name has a letter like ł cannot open files in their own folder
state_items: [S046]
tags: [windows, build, paths]
created: 2026-12-22
updated: 2026-12-22
---

# On Windows, openSU may not open files under a user folder with letters outside the code page

Raised 2026-12-22 by the build-tooling agent; not reproduced in openSU.

Read in the source: no Windows program here has a manifest that sets the UTF-8 code page, and paths go through
narrow strings in many places (`path::string()`), which use the machine's code page without one.

Proposed: pin `SomeoneIsWorking/target-platform` at dc0d248 or later, include its
`cmake/windows_utf8_manifest.cmake` and call `target_platform_utf8_manifest(<target>)` for each executable built
on Windows. Its author checked it with llvm-mingw under Wine; clang-cl, which openSU's Windows build uses, is
untried.

To prove: openSU's Windows build run as `USER=Łukasz` with a new Wine prefix, from a folder named `Łukasz`,
before and after. René is not enough: é is in the usual code page.
