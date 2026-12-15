---
id: 287
title: openSU blocks sleep and screen dimming
status: open
created: 2026-12-15
updated: 2026-12-15
---

# openSU blocks sleep and screen dimming

Reported 2026-12-15 (Fedora): openSU keeps the machine from sleeping and the screen from dimming.
Expected:
- Not serving games (the Ally, which should be able to go off): openSU never blocks sleep.
- Serving games ("server mode": a device other openSUs play on, see
  [game-server-toggle](../plans/game-server-toggle.md), [client-only-device](../plans/client-only-device.md)):
  it may keep the machine awake to serve, but it never blocks the screen from dimming.

Not yet traced. openSU's own code has no screensaver or sleep inhibitor, so the suspects are
SDL's default (SDL turns the screensaver off while a window is open unless
`SDL_HINT_VIDEO_ALLOW_SCREENSAVER` is set), Gamescope, and a running game's own inhibitor.
Serving today is Settings › LAN › Share games here (`lanShareGames`, `src/app/lan_settings.cpp`),
the player said 2026-12-15; it sits in the wrong place and moves to Settings › Streaming
([game-server-toggle](../plans/game-server-toggle.md)).
