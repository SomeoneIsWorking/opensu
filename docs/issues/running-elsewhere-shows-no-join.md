---
id: 636
title: A game another device is streaming right now says nothing of it and offers no Join
status: investigating
symptom: Astro Bot is streaming from fedora to the Ally; its page on the Mac says only "Play on fedora"
state_items: [S067]
tags: [ui, details, lan, remote-play]
created: 2026-12-29
updated: 2026-12-30
---

# A game another device is streaming right now says nothing of it and offers no Join

Reported 2026-12-29 on the Mac with a picture of Astro Bot's page while fedora streams it to the Ally. The page shows "Installed on fedora"
and "Play on fedora: AstroHybrid", no sign that it is being played or where, and no way to join.

Wanted: the page says the game is running and on which device, and the first button is Join.

## Cause

- The listing a paired openSU reads (`GET /lan/library`) said who plays a running game by profile and never on which
  device, and the page's facts (`ui::game_details:factsOf`) did not say that it runs at all.
- The page made its first button from what is installed here or can be streamed, so a running game had no row of its
  own: since 624 its Play read "Join or continue" and asked.
- The Mac in the report ran a version from before 624, which is why it read "Play on fedora".

## Fix, built with its tests passing, not yet seen

- The listing also says on which devices the game is played, whether at the host itself, and whether it is full
  (`lan::wire::Seats`).
- The page has a "Now" fact, "Running on fedora, played on bazzite", and leads with **Join**, then **Continue here**, before the
  copies here and any Install. No question comes between.
- A full game has Continue here only. A game this device plays already has Resume, which goes back to it.
- An openSU that does not say where it is played is named alone: "Running on fedora".
- A tile's menu, the split style's Play and Now playing keep one "Join or continue" with its question; tiles keep
  their mark and "Playing now".

Both ends need the version with the fix for the device's name. To see: Astro Bot from fedora on the Ally, its page open on
the Mac while the game starts and ends.

On the Mac 2026-12-30: not seen, as no game ran on another device during the look. The installed openSU there has the fix (38a16f084).

Seen on the Mac 2026-12-30 (cd3d43884, hidden), Astro Bot running on fedora (0.7.2-1199) and streamed to the Ally, nothing pressed:

- Right: Home names it "Playing now, On fedora"; its page leads with Join, then Continue here with "Moves the game to this device".
- Wrong: the page has no "Now" fact, so it does not say that the game runs, or where. `ui/game_details.cpp:detailsOf` fills
  `running` only from `copies`, and a game with a single copy comes with none, so the page built from `game` itself never got the
  fact. Fixed 2026-12-30: `game` is counted as running there too, with a test of a game only another openSU has. Not yet seen.
- Not known: whether fedora names the Ally, as that fact would show it. The end of the game was not watched.
