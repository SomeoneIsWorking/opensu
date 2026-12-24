---
id: 531
title: Asking a paired openSU for its Steam sign-in lapses when the phone leaves openSU
status: investigating
symptom: The question on Fedora vanishes when the phone switches to another app, and comes back when openSU is in front again
state_items: [S077]
tags: [android, lan, sign-in]
created: 2026-12-24
updated: 2026-12-24
---

# Asking a paired openSU for its Steam sign-in lapses when the phone leaves openSU

Seen on the HONOR 600 on 2026-12-24: the phone asked Fedora for its Steam sign-in, the player left openSU to read a
message, and Fedora's question closed before Allow could be pressed. It came back once openSU was in front again. An
ask should stay open for a while after its app goes to the background, and Allow should then reach it.

The host kept an ask for two minutes, as long as a pairing, and the asker gave up at its first poll that did not reach
the host, which is what an app in the background gets from Android. An ask now stands for ten minutes
(`src/lan/peer_ask.hpp:askPatience`), `LanNode::copyLogin` keeps polling through a lost network until then, and a
peer's new ask replaces the one it left. Still to be seen on the phone.
