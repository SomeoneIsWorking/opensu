---
id: 378
title: Launching a host's game through the Ally's control channel starts it without a stream
status: open
created: 2026-12-20
---

# Launching a host's game through the Ally's control channel starts it without a stream

Seen 2026-12-20: `POST /game/launch lan:<host>:own:2` on the Ally started Expedition 33 on the
Fedora host, but the Ally did not show the stream; the player started it from the Ally by hand.
The command was cut short, so what it left on each side is not known. Reproduce with a full run of
the same request and read both sides' `/state` and logs.

## What the logs show

- 10:27:06 the request reached the Ally's openSU, which asked fedora to stream and started
  playing (fedora took the Ally as guest 1, its sound reached the Ally).
- 10:27:08, 2.6 s later, the Ally logged "the player ended remote play", and fedora closed the game.
- The player's own launch at 10:27:19 logged the same start, then had no picture for 5 s while Wine
  started, and then played.

Not known: whether the Ally's screen showed the stream's view during those 2.6 s, or only its
library, and what ended it. Next run: launch through the control channel and read the Ally's
`/state` (`remotePlay`, `screen`, `inGame`) each second until the picture comes.
