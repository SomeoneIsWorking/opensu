---
id: 647
title: A friend without the game plays online with the one who has it
status: planned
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
   Google Play and GitHub at risk. Not built. Homebrew and games that may be passed on are the exception.

The first is what gets built for commercial games. The player was told why the second is left out for them.

Said further on 2026-12-30: meant mainly for libretro games, and for games that support it, which say so through the SDK.

- **Libretro games** play on the host's copy over the stream. One that may be passed on, homebrew above all, is sent to the friend, who
  then runs it with netplay's lower delay. openSU offers sending only for a game known to be free, by its hash or its source, never by the
  player's word alone.
- **A game with the SDK** says which of its files a friend may be given (`share`): those its makers may give away, such as the game itself
  when it is free, its mods, levels and settings, so that both sides match. Files taken from a commercial disc or ROM are never among
  them, and a port that needs them asks the friend for their own, or is streamed.
- Sent files go over the sealed connection of the online game, are checked by hash, and are kept only where the friend says so.

Suggested on 2026-12-30: a list of downloads as Fightcade players use, a JSON file that names where each ROM is fetched from when a game
is joined. The mechanism is taken for free games: a list gives a game's hash and its maker's download, and a friend who joins without the
game gets it from there, so the host sends nothing. A list of commercial ROMs is not read, whoever wrote it.

## Order

1. Remote play's stream over the sealed connection online play makes, with its rate following the upload.
2. In Play online: a friend whose openSU does not have the ROM is offered to play on the host's, in place of the refusal.
3. `share` in the SDK, and sending the libretro games known to be free.
4. A look at the delay between two real networks before it is offered for fast games.
