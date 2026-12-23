---
id: 245
title: A host's game with its own cover shows a blank tile on the guest
status: open
created: 2026-12-07
updated: 2026-12-23
---

# A host's game with its own cover shows a blank tile on the guest

Status: fixed in code 2026-12-07; the Mac's tile not yet seen.

The player, 2026-12-07 (MacBook Air guest, Fedora host), with a screenshot of the Mac's shelf for
"Nebula Reset · On fedora": a grey tile with an "N" and the Linux badge: "iirc Nebula Reset shows its
own icon in Fedora but doesn't show it remotely".

On Fedora the tile shows the game's own icon; the guest gets no picture for it.

Cause: `SharedLibrary::share` (`src/lan/shared_library.cpp`) offered only `Game::artwork`, the
cover. Nebula Reset has none: Fedora draws its own icon (`Game::icon`, the desktop entry's
`Icon=` PNG) on a blank tile, and that icon never went to the guest.

Since 2026-12-07 a listed game carries `icon`, a token for its own icon (PNG, JPEG or WebP), served
like a cover; the guest caches it beside the covers, sets `Game::icon` and keeps it in
`lan-library.json`, so its tile draws the icon as the host's does. The Ally, after restarting on
the change, lists Fedora's Nebula Reset with `icon` set to a cached PNG; Fedora logs
`sharing 163 installed games, 165 covers and icons`.

2026-12-23: left is one look: the Library on the Ally, or another guest, with Fedora's Nebula Reset in view,
its tile showing the game's own icon.
