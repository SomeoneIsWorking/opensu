---
id: 637
title: A game shows another game's art when SteamGridDB does not have its title
status: resolved
symptom: Toy Story 2 on the PC shows with the cover, wide picture and logo of Disney Pixar's Brave
state_items: []
tags: [artwork, steamgriddb]
created: 2026-12-29
updated: 2026-12-29
---

Reported 2026-12-29 on the Mac: the PlayStation Toy Story 2 of the PC has everything of Brave. The user suspects the two were matched
by the words Disney and Pixar alone.

Wanted: a game that shares only its maker's name is no match, and a game without art shows none rather than another game's.

The dump's name is "Disney-Pixar Toy Story 2 - Buzz Lightyear to the Rescue! (USA)". `SteamGridDb::lookUp` searches SteamGridDB for
that title and takes the first answer, whatever it is called.

Cause: `SteamGridDb::lookUp` never compared the answer's name. Toy Story 2's shortcut names its art and that cover is right on both
devices; the pictures belong to the disc image, whose name begins with the maker's. Of the 148 logos kept on the PC one more is another
game's: Baldur's Gate: Dark Alliance has that of its sequel.

Fix (built with its tests passing): an answer counts only when `library::matchingTitle` says it is that game, and a name that starts with Disney or
Pixar is searched without it as well. Pictures already fetched carry no name, so the wrong ones stay until deleted. After the install,
delete on each device `artwork/hero` and `artwork/logo` of both games and Toy Story 2's `fitted` files; before it, the old openSU would
fetch them again.

2026-12-29: installed on the PC and the Ally, and the wrong pictures deleted there. On the PC both games fetched their own: Toy Story 2's
cover, wide picture and logo, and Dark Alliance's logo without the sequel's number. The Ally fetches its own when they are next shown.

2026-12-29: dc464d68a installed on the Mac and the same pictures deleted there. It fetches its own when they are next shown.

2026-12-31, on the Ally: Toy Story Racer still had the cover of Brave, fetched on the 23rd and the 26th before the fix. Deleting by hand only
reached the games someone had noticed. `lookupKey` now marks what was searched by its name, so every cover kept from such a search before the
fix is fetched again on every device.
