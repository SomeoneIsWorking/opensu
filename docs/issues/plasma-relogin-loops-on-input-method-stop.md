---
id: 318
title: A Plasma relogin loops while the input method keeps the old KWin's stop open
status: resolved
symptom: switching from openSU's session back to Plasma, startplasma exits 4 again and again (37 times in 11 s once, about 45 s another time) on a blank screen until the old session's user units are gone
state_items: []
tags: [keyboard, input-method, session, plasma]
created: 2026-12-16
updated: 2026-12-16
---

# A Plasma relogin loops while the input method keeps the old KWin's stop open

Seen on the Ally (opensu-os image `3caabb13`, 2026-12-16 03:04 and 03:14) during issue 316's session
switches. Each relogin's `startplasma-wayland` asks the user manager for
`plasma-workspace-wayland.target`. The manager refuses because the last Plasma session's
`plasma-kwin_wayland.service` still has a stop job queued ("Transaction ... is destructive"), so
startplasma exits 4 and plasmalogin's `Relogin=true` signs in again at once.

That stop began at 03:13:30 and ended at 03:14:31 with "State 'final-sigterm' timed out", when systemd
sent SIGABRT to the one process left in the unit's cgroup, `opensu-input-method`. Its core dump
puts the main thread in `KeyboardPanel::paint` → `SDL_WaitAndAcquireGPUSwapchainTexture` → Mesa's
`wsi_wl_swapchain_acquire_next_image_explicit` → `drmSyncobjTimelineWait`. That wait is for a buffer
release from a KWin that has already exited, and SDL waits with no timeout (`SDL_MAX_UINT64`). The
SIGTERM it got with KWin went to SDL's handler, which only queues `SDL_EVENT_QUIT` for a loop that
never comes back to read it.

Cause: `src/input_method/keyboard_panel.cpp` let SDL take SIGTERM, so the panel lived out the stop
timeout whenever KWin went first. It now sets `SDL_HINT_NO_SIGNAL_HANDLERS`, and SIGTERM ends it at
once; it holds no state to save.

Reproduced in the opensu-os image's nested KWin (`kwin_wayland --virtual`, both processes sent SIGTERM
together as systemd does): before the change the method was alive 20 s later; after it, gone
within 1 s, its panel still translucent.

Shown on the Ally (2026-12-16 10:09, opensu-os image `3e9cdc64`): Plasma → openSU through
`opensu --switch-to-session`, then openSU → Plasma through Guide › Switch to desktop. The old
Plasma session's `plasma-kwin_wayland.service` stopped in 0.44 s (10:09:04.19 → 04.63). openSU's
session started 6 s after the switch, Plasma's workspace 4.7 s after Switch to desktop. No
startplasma exited with 4 and no unit timed out, and the walk ended on the desktop.
