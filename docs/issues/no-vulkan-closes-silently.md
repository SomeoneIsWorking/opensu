---
id: 423
title: openSU closes without a word on a device without Vulkan
status: open
symptom: On an Android television without Vulkan openSU opens and closes at once, with no message.
state_items: []
tags: [android, television, graphics]
created: 2026-12-23
updated: 2026-12-23
---

Reported 2026-12-23 on a Vestel television (Android 11, no Vulkan device; `docs/plans/android-tv.md`), 0.7.2-532
installed from its APK.

Likely path, from the code: creating the GPU device fails and the exception reaches `main` (`src/main.cpp`), which
logs it and returns 1. The log is in the app's private folder, so the player only sees the app close.

Wanted: a screen that says why openSU cannot start here and closes on a press, drawn without the GPU: on Android
a plain system view, before the native part starts when no Vulkan device is found. A desktop start that cannot open
the GPU says it too.
