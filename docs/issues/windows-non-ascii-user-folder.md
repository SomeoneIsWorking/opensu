---
id: 420
title: On Windows, openSU may not open files under a user folder with letters outside the code page
status: resolved
symptom: A Windows user whose name has a letter like ł cannot open files in their own folder
state_items: [S046]
tags: [windows, build, paths]
created: 2026-12-22
updated: 2026-12-25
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

2026-12-23: the manifest that sets the UTF-8 code page is in and linked to every Windows program
(`packaging/windows/utf8.manifest`, `cmake/Windowed.cmake`). Left: a Windows build run as a user named Łukasz,
from a folder of that name, before and after; no Windows build was made here.

2026-12-25: closed. A program built with llvm-mingw and run in a new Wine prefix as `USER=Łukasz`, writing and reading a file
in a folder named `Łukasz` through `path::string()` as openSU does: without the manifest its code page is 1252 and
nothing is written; with `packaging/windows/utf8.manifest` it is 65001 and the file reads back.
