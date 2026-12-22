---
id: 160
title: A paired device sees the host's game but cannot close it or start another
status: open
created: 2026-12-02
updated: 2026-12-22
---

# A paired device sees the host's game but cannot close it or start another

Reported 2026-12-02 (ROG Ally, Fedora hosting): the Ally says fedora is playing Super Metroid, but
nothing anywhere closes it to start another game, though the Ally is paired.

Status: open, to be seen. A paired device with control may continue or close the host's game without
a linked profile since 2026-12-02 (544036a5f, plan
[paired-device-permissions](../plans/paired-device-permissions.md)); not yet shown between two
machines whose profiles are not linked. Rules are in [remote-busy-host](../plans/remote-busy-host.md).

## Cause (2026-12-02)

The game was the agent's own Super Metroid test on Fedora, started as Fedora's Player 1. The
Ally's Player 1 is a profile of its own, not linked with Fedora's (`lanPaired` covers the
openSUs, not the profiles), so `app/busy_host.cpp` `BusyHost::ask` finds the Ally's profile
not in the game's `playingAs` and offers only Ask to join it and Cancel, as the rules say for
another profile. The only way to link today is Settings › LAN › Profiles on fedora › Copy, which
makes a second profile on the Ally rather than linking the one already there.

## Next

Let an existing profile be linked with one on a paired openSU (the same person), so the
busy question offers Continue it here and Close it and play.

## The player's call (2026-12-02, ROG Ally)

"Being paired but not linked is something I didn't think about. I guess if paired then we can do
the game manage thing. It's a bit complicated to think about for me. Do we make it so pairing and
linking are the same thing? Do we make sync optional so same profile can have different saves? How
do we do that? We can ask Fable for both things (this and game settings)". A design is being drawn
up with Fable.

2026-12-02 (ROG Ally): a device that can start a game remotely should also be able to
close the running game, perhaps through paired device permissions.
