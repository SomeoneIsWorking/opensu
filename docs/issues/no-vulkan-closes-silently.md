---
id: 423
title: openSU closes without a word on a device without Vulkan
status: resolved
symptom: On an Android television without Vulkan openSU opens and closes at once, with no message.
state_items: []
tags: [android, television, graphics]
created: 2026-12-23
updated: 2026-12-23
---

Reported 2026-12-23 on a Vestel television (Android 11, no Vulkan device; `docs/plans/android-tv.md`), 0.7.2-532
installed from its APK.

Cause: `ShellApp::openWindow` (`src/app/shell_app.cpp`) logs a GPU that does not start and returns false, `main`
returns 1 and SDL finishes the Activity. The log is in the app's private folder, so the player only sees it close.

Fix, two checks that lead to one page, `NoGraphicsActivity`, plain system views in a process of its own:

- Before native main: `ShellActivity.drawsHere` passes a device that declares Vulkan 1.0.3, and otherwise asks the
  loader for a device (`android::findsVulkanDevice`). The television's loader makes an instance and lists none.
- After it: `openWindow` calls `sayNoGraphics` with what the GPU said, for a device that is there and fails.

OK on Close and Back both close it. A desktop start says it in a message box; a hidden run and the login session
only log it.

Check, with a debuggable APK: `OPENSU_NO_VULKAN=1` in `files/environment` for the first page, `SDL_GPU_DRIVER=none`
for the second. Seen so on the tablet on 2026-12-23 (0.7.2-579) with a remote's keys: both pages show, OK and Back each
close them, and the next start shows them again.

Seen on 2026-12-23 in an Android 11 emulator (0.7.2-584): with no Vulkan declared and no device, the first page; with
Vulkan declared but no device behind it, the second. Back closes it. The television itself has not been tried again,
and the desktop's message box has not been seen.
