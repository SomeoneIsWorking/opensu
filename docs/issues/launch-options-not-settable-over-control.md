---
id: 642
title: A game's launch options can't be set over the control channel
status: resolved
symptom: POST /game/setting answers 404 for launchOptions, so an agent can only edit the file while openSU is closed
state_items: []
tags: [control, launch]
created: 2026-12-29
updated: 2026-12-29
---

# A game's launch options can't be set over the control channel

Asked for 2026-12-29 on the Mac, when crash logging for Resident Evil 5 couldn't be turned on in the running openSU: make it settable from
outside while openSU is open. `/game/setting` takes only the keys the settings page's schema holds, and the launch options are kept
beside it (`library::launchOptionsKey`, asked by `LaunchOptionsPrompt`).

Fixed: `/game/setting` takes `launchOptions` too, through the check and the save the Launch options box uses (`library::keepLaunchOptions`).
