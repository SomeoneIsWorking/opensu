# A paired device sees the host's game but cannot close it or start another

Reported 2026-12-02 (ROG Ally, Fedora hosting): "On Ally it says fedora is playing Super Metroid
which is fine but there is no option to exit it and start another game anywhere even though Ally
is paired."

Status: open. Rules are in [remote-busy-host](../plans/remote-busy-host.md).

## Cause (2026-12-02)

The game was the agent's own Super Metroid test on Fedora, started as Fedora's Player 1. The
Ally's Player 1 is a profile of its own, not linked with Fedora's (`lanPaired` covers the
Painted Walls, not the profiles), so `app/busy_host.cpp` `BusyHost::ask` finds the Ally's profile
not in the game's `playingAs` and offers only Ask to join it and Cancel, as the rules say for
another profile. The only way to link today is Settings › LAN › Profiles on fedora › Copy, which
makes a second profile on the Ally rather than linking the one already there.

## Next

Let an existing profile be linked with one on a paired Painted Wall (the same person), so the
busy question offers Continue it here and Close it and play.
