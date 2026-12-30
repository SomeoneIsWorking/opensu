---
id: 647
title: A friend without the game plays online with the one who has it
status: in-progress
created: 2026-12-30
---

Asked on 2026-12-30: ROM sharing in online play, so that the friend needs no copy of the game.

Today both sides of an online game need the same ROM, as each runs it ([online.md](../design/online.md)).

## Two ways

1. **The host streams it.** The game runs on the host alone, and the friend gets its picture and sound and plays as the next player: Play
   Together ([remote-play-together.md](remote-play-together.md)) over the way through the internet that online play has. No copy of the
   game leaves the host, and it works for every game with several players on one screen, not only ROMs. The cost: the friend's
   buttons take the way to the host and back, and the host's upload has to carry the picture.
2. **The host sends the ROM.** The friend's side runs it as now, with the lower delay of netplay. For a commercial game this hands out a
   copy to somebody who does not own it, which is copyright infringement for both, and a feature made for it puts openSU's place on
   Google Play and GitHub at risk. Not built.

The first is what gets built for commercial games. The player was told why the second is left out for them.

Said further on 2026-12-30: meant mainly for libretro games, and for games that support it, which say so through the SDK.

- **Libretro games** play on the host's copy over the stream. Online play sends no ROM, and openSU keeps no list of free games and does not
  judge which are (decided 2026-12-30: such a list is not wanted).
- **A game with the SDK** says which of its files a friend may be given (`share`): those its makers may give away, such as the game itself
  when it is free, its mods, levels and settings, so that both sides match. Files taken from a commercial disc or ROM are never among
  them, and a port that needs them asks the friend for their own, or is streamed.
- Sent files go over the sealed connection of the online game, are checked by hash, and are kept only where the friend says so.

Suggested on 2026-12-30: a list of downloads as Fightcade players use, a JSON file that names where each ROM is fetched from when a game
is joined; and made clear the same day: a general means of fetching, as a torrent client is, not one for pirated games. Taken so:

- **Download lists.** The player adds a list, by file or address: each entry has a file's name, system, hash and address. openSU reads
  any list alike and does not judge what is in it, as a browser does not. Homebrew, a player's own server and mods are such lists.
- Whoever joins an online game and lacks its file is told so, and when one of their own lists has that hash they are offered the download,
  with the address shown. Nothing is fetched without their yes, and a file whose hash differs is thrown away.
- openSU brings no list, names none, links to none and does not search for any; neither do its texts, its pictures or its site. A list
  is not passed on to the friend by the host.
- The Google Play build does not have download lists (decided 2026-12-30); every other build does, the APK from GitHub included.

## Built

- 2026-12-30, step 1: both ends of a stream go over the internet ([online.md](../design/online.md), "A stream over the internet"). Nothing
  offers it yet. Tried over a simulated line and on one machine, not between two homes.
- 2026-12-30, step 2: in Play online, a friend with no copy of the game is offered to play on the host's machine; the host's openSU starts
  the game and streams it. Shown in the lab (`tools.nat_lab online-stream`): two openSUs behind routers of their own, an upload of
  8 Mbit/s, one minute at 5 to 6 Mbit/s with nothing lost and a round trip of 40 to 50 ms. Not tried yet: two homes, the friend's
  buttons in a game for two. The host has to run inside Gamescope, as for all of remote play; elsewhere the friend is declined as before.

## Order

1. Remote play's stream over the sealed connection online play makes, with its rate following the upload.
2. In Play online: a friend whose openSU does not have the ROM is offered to play on the host's, in place of the refusal.
3. `share` in the SDK, after its online play (603 step 4), which it needs
   ([port-sdk.md](../design/port-sdk.md#playing-online)). Built: a game's mods, levels and settings, and the game itself where it is free; shown with the example port.
4. Download lists.
5. A look at the delay between two real networks before it is offered for fast games.
