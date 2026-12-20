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
