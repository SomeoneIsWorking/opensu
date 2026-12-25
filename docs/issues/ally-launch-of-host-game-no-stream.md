---
id: 378
title: Launching a host's game through the Ally's control channel starts it without a stream
status: resolved
created: 2026-12-20
updated: 2026-12-23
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

- The launch's ssh session on the Ally had closed 0.2 s after the stream began, and no other opened
  until 10:27:54, so no control-channel request ended it.
- On the player's own launch the first picture took 12 s (10:27:19.8 to 10:27:31.7), the launch card
  up until then.

## What ended it

"The player ended remote play" is logged by `RemotePlay::end` alone, called by the launch card's
Cancel (B on it), the Guide's Close game, `/game/close` and `/remote/end`. With no request on the
channel, that leaves a press on the Ally while the card waited for the picture. It is an inference:
the log did not say which. `PanelFlow::leave` now logs "the player cancelled the start of <title>".
`/game/launch` on a `lan:` game goes the way Play does, so no fault was found in it.

Left to show: `POST /game/launch lan:<host>:<id>` on the Ally with nobody touching it, then `/state`
each second (`remotePlay`, `screen`, `inGame`) until the picture comes, about 12 s for a Wine game.
If it ends early again, the new line, or its absence, says whether the card's Cancel did it.

Shown 2026-12-23 between two hidden openSUs on Fedora: `/game/launch lan:<host>:<id>` reached the
picture with nobody touching it. The Ally itself, with a Wine game, is still to be shown.

2026-12-25: closed. The launch goes the way Play does and reached the picture twice between hidden openSUs; what ended the
first one was a Cancel on the card, which the log names now.
