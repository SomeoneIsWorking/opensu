---
id: 551
title: A game that ends at once tells the guest that the host stopped answering
status: resolved
symptom: Playing another openSU's game that fails to start shows nothing for 5 s, then "the host stopped answering"
state_items: []
tags: [remote-play, stream]
created: 2026-12-25
updated: 2026-12-25
---

# A game that ends at once tells the guest that the host stopped answering

Seen 2026-12-25 between two hidden openSUs: the host's game could not start and was over 10 ms after the seat was made.
The guest, which had not sent its first packet yet, waited 5 s and said "the host stopped answering".

Cause: `src/stream/host_stream.cpp:HostStream::end` sent the reason to a guest whose address it did not know yet, which
sends nothing, and closed the session. The same went for "the game is no longer installed there", "a game is already
running there" and "the game could not start there".

Fix: an end before the guest has come is kept and told as its first packet arrives; a guest that never comes ends the
session after 20 s as before. `stream` covers it (`anEndBeforeTheGuestCameIsToldAsItComes`).
