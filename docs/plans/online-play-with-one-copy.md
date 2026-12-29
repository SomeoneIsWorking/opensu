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

The first is what gets built. The player was told why and that the second is left out.

## Order

1. Remote play's stream over the sealed connection online play makes, with its rate following the upload.
2. In Play online: a friend whose openSU does not have the ROM is offered to play on the host's, in place of the refusal.
3. A look at the delay between two real networks before it is offered for fast games.
