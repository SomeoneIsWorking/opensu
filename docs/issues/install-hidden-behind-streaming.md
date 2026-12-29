---
id: 633
title: A game a paired device can stream has its Install tucked away under More
status: resolved
symptom: Slay the Spire on the Mac offers "Play on fedora" and no Install on its details page
state_items: [S067]
tags: [ui, details, lan]
created: 2026-12-29
updated: 2026-12-29
---

# A game a paired device can stream has its Install tucked away under More

Reported 2026-12-29 on the Mac with a picture of Slay the Spire's details page: not installed here, on fedora, so the first button plays
it from there. Install is not on the page. Putting streaming first is right, but it is no reason to move Install further in.

Wanted: a game that can be installed here keeps Install on the page itself, right after the play button, whether or not it can be streamed.

`ui::detailsOf` (`src/ui/game_details.cpp`) put the Install of the version that would lead the page on More once a stream led instead.
It is now the first row under the play button. The Installs of a game's other versions stay on More, as 616 asked. Test: `game_details`.
