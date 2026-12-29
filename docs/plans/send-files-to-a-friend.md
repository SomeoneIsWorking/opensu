---
id: 648
title: Send a file to a friend
status: planned
created: 2026-12-30
---

Asked on 2026-12-30: a plain way to send files to a friend, in place of online play handing over a missing game
([online-play-with-one-copy.md](online-play-with-one-copy.md)).

- **Any file.** The player picks files or a folder in openSU's own file browser and sends them: saves, screenshots, clips, mods,
  settings, documents. openSU does not look at what they are, as a mail or chat program does not.
- **Two ways to reach the friend.** An openSU on the same network or paired with this one is picked from a list. Anyone else gets a code,
  as online play's: Lucent's connector takes it to a direct sealed path, with no server that holds the file and no relay.
- **The friend decides.** They see who sends, the names and the size, and nothing is written before they accept. It lands in a folder they
  choose, Downloads at first. Nothing received is opened, run or added to the library by itself.
- **Safe to receive.** Names from the other side are reduced to plain file names inside the chosen folder, an existing file is never
  overwritten, the size said beforehand is the limit, free space is checked first, and each file is checked by hash.
- **Long transfers.** Progress, speed and Cancel on both sides; a broken one goes on where it stopped. It gives way to a running game or
  stream.

It stands by itself: online play does not open it, suggest it or fill it in when a friend lacks a game.

## Order

1. The transfer and its tests over Lucent's sealed link. `ReliableLink` is made for small messages, so what a large file needs is settled
   there first.
2. Send and Receive between openSUs on the same network.
3. The same by code over the internet.
