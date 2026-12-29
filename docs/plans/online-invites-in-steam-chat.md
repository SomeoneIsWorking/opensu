---
id: 617
title: An online game's invitation goes through Steam chat and shows as a Join button
status: planned
created: 2026-12-29
---

# An online game's invitation goes through Steam chat and shows as a Join button

Asked 2026-12-29: friends are invited to online play from openSU, by a text in Steam chat that openSU recognises and shows as
a button. Part of the port SDK's online play ([603](port-sdk.md), [design](../design/port-sdk.md#playing-online)); built with it.

- The message is one a person can read and use without openSU: the game's name and the join code, the code on a line of its own.
- openSU shows Join only for a message it can read whole: the known form, a game it knows, a code of the length and letters
  that game's codes have. Anything else stays text. Nothing in it is a path, a link or a start argument.
- The button names the game and the friend, and nothing happens until it is pressed. The library's own title is shown, not
  the message's.
- Join takes the same way as a pasted code: a game that is not installed is offered first.
- An invitation that is old or already used says so when the join fails; it is not kept apart from the message.
- Sending needs a press on the friend. The code then passes through Steam, which the invite screen says.
