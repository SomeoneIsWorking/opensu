---
id: 245
title: A host's game with its own cover shows a blank tile on the guest
status: resolved
created: 2026-12-07
updated: 2026-12-25
---

# A host's game with its own cover shows a blank tile on the guest

The player, 2026-12-07 (MacBook Air guest, Fedora host), with a screenshot of the Mac's shelf for
A Godot game shared by Fedora: a grey tile with its first letter and the Linux badge.

On Fedora the tile shows the game's own icon; the guest gets no picture for it.

Cause: `SharedLibrary::share` (`src/lan/shared_library.cpp`) offered only `Game::artwork`, the
cover. The game has none: Fedora draws its own icon (`Game::icon`, the desktop entry's
`Icon=` PNG) on a blank tile, and that icon never went to the guest.

Since 2026-12-07 a listed game carries `icon`, a token for its own icon (PNG, JPEG or WebP), served
like a cover; the guest caches it beside the covers, sets `Game::icon` and keeps it in
`lan-library.json`, so its tile draws the icon as the host's does. The Ally, after restarting on
the change, lists Fedora's Godot game with `icon` set to a cached PNG; Fedora logs
`sharing 163 installed games, 165 covers and icons`.

2026-12-25, two paired openSUs in hidden runs: a host's game with only its desktop entry's icon, no cover, shows that
icon on the guest's Library tile.
