---
id: 137
title: LAN covers unreadable on the first start after the cache folder moves
status: resolved
created: 2026-12-01
updated: 2026-12-01
---

# LAN covers unreadable on the first start after the cache folder moves

Reported 2026-12-01 by the Mac session (Air, macOS), on the first start after the rename moved
`~/Library/Caches/openSU` to `Caches/Painted Wall`: 306 lines of `[artwork:warn] lan:…: cover
unreadable: cannot open …/Library/Caches/openSU/lan/<peer>/<file>` within three seconds, until
the host's fresh listing replaced them.

Cause: `src/lan/remote_library.cpp` `RemoteLibrary::save` kept each remote game's cover as an
absolute path into the cache, so the listing it reads back at start pointed into the old folder.

Fix: a cover inside the cache folder is kept relative to it and resolved against the folder when
read, so the listing follows the folder wherever it moves. A listing saved before this still holds
absolute paths; it reads as before and is rewritten relative the next time a host answers.
