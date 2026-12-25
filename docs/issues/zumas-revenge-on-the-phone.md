---
id: 542
title: Zuma's Revenge crashes at start on the phone, then shows white and its sound stutters
status: resolved
symptom: PopCap's "Fatal Error!" box on a blue desktop; past it a white screen and harsh, broken sound
state_items: []
tags: [android, wine, dxvk, adreno, audio]
created: 2026-12-25
updated: 2026-12-25
---

# Zuma's Revenge crashes at start on the phone

Reported on 2026-12-25 on the phone (HONOR 600, Adreno 722, openSU 0.7.2-863, Wine for Android 11.22-3), with the
screen to look at. After the first fix below: still white, and the sound breaks up painfully.

Crash: win32u declares every buffer of a 32-bit game as one a hardware buffer can back. The Adreno driver binds such a
buffer to imported memory alone and refuses ordinary memory, so DXVK got no buffers at all. wine-android
`tests/buffer-memory` shows it without Wine: plain buffers bind to both, and 16 rounds of 4 MB each way come back
without a wrong word, cached or not, synced or not. win32u now leaves the declaration out on this driver.

White: Adreno's compiler refuses a pipeline whose shader copies a specialization constant with `OpCopyObject`, which
DXVK's fixed-function shaders did. The DXVK fork writes it another way; the loading screen and the name box are drawn.

Sound: DirectSound kept less queued than the phone's mixer takes at once, so it ran dry at every pull. Wine's AAudio
driver now reports the latency that makes it keep enough. Shown by a test program on the phone.

Details: wine-android `docs/issues/zuma-on-adreno.md`. The fixes are in Wine for Android 11.22-5.

Seen on the phone on 2026-12-25 with the published 11.22-5 (0.7.2-935): it starts with no error box, the loading page holds until
its window (50 s), the title and the first scene have their colours, and both sound streams took 48,000 frames a second with
no underrun over loading and title. The sound was read from the streams, not heard.
