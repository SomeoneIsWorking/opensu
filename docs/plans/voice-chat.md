---
id: 620
title: Voice chat with friends
status: planned
created: 2026-12-29
---

# Voice chat with friends

Asked 2026-12-29 whether it is possible. Answered only; nothing is decided or built.

**Steam's own voice: probably, and a large piece of work.** Steam's messages for it are known from its web client
(SteamDatabase's `service_voicechat.proto`, `service_webrtc.proto`): a call is asked for, answered and ended over the same
connection the text chat uses, and the sound goes to Valve's servers by WebRTC. fumarole can do the first part as it does
messages. The second needs a WebRTC implementation, which neither it nor openSU has. No program other than Valve's was found
doing it, it is undocumented, and it can stop working at any time. The gain: the friend needs only Steam.

**openSU's own, between two openSUs: yes, and smaller.** The path between two players exists (`docs/design/online.md`: direct
or ZeroTier, sealed), and so do Opus and the sound output. Missing: the microphone, echo cancelling, evening out late packets,
who is speaking, mute. Both need openSU, and it starts with two people.

Suggested order when it is wanted: openSU's own first, started from an online game and later from a friend's page through an
invitation ([617](online-invites-in-steam-chat.md)); Steam's own after a trial that only answers a call.

Either way the microphone is off until the player turns it on, and a sign shows while it is on.
