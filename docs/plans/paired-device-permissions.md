---
id: 164
title: Paired devices: permissions for play and control, linked profiles for saves
status: done
created: 2026-12-02
updated: 2026-12-23
---

# Paired devices: permissions for play and control, linked profiles for saves

Asked 2026-12-02 (ROG Ally): see [remote-busy-host-no-close](../issues/remote-busy-host-no-close.md)
for the player's words (a device that can start a game remotely should also be able to close the running game and the like; perhaps paired-device permissions).

## Status

Decided 2026-12-02: the player left the choice to the agent; built as proposed below.

Built 2026-12-02: the two switches per paired device (`PeerBook::allow`, Settings › LAN), the
host's listing telling a guest whether it may control (`Listing::control`, `Game::hostControl`),
`/lan/close` and the start of a new game refused without control, continuing a running game as
the profile playing it with control, the ROM and install file routes refused without copy, and the
busy question (Continue it here, Close it and play, asking once before closing another profile's
game). Not built yet: linking existing profiles ("Is Player 1 on fedora you?") and its migration.

## Proposed design

- Pairing is about devices: a paired device may play and control games on the other. This
  replaces "same profile" as the test for Continue it here and Close it.
- Linking is about saves: a linked profile is the same player and its saves sync. An unlinked
  profile on a controlling device plays the host's games with the host's saves; its own stay local.
- Per paired device, held by the side that grants them, both on at pairing:
  "Play and control games here" (start, continue, close, close and play another) and
  "Copy games and ROMs from here" (ROM import, Copy to this device, BIOS).
- With control off the device is a friend's: it sees "Playing <game>" and gets Ask to join it.
- Pairing ends with "Is Player 1 on fedora you?" (Yes, share my saves / No, keep saves separate);
  with several profiles, "Who are you on fedora?". Never linked silently.
- Settings › LAN › <name>: the two switches, Saves (linked with whom, Unlink, Share a profile's
  saves…), Profiles on <name>, ROMs on <name>, Remove.
- Busy question with control on: Continue it here, Close it and play <game>, Cancel; closing
  another profile's game asks once first.
- Migration: existing pairings get both switches on; a one-time "Is Player 1 there you?" links
  the existing profiles; a game with saves on both sides stands as a Conflict, never newest-wins.
- Rejected: pairing auto-links matching profiles (silently merges two people's saves in one
  household, and still leaves a device that can start a game unable to close it).
- Optional, last: Game settings › Saves › "Keep this device's saves separate" per game.

## Changed by plan 213 (2026-12-23)

The permission to control games per device is gone: hosting games for other devices is one switch
([game-server-toggle](game-server-toggle.md)). Copy from here stays per device.

## Linking the profiles there are (2026-12-23)

Settings › LAN › Profiles on <name> has, beside Copy for each profile there, "<their profile> there
is <the profile played as> here". After a question here and Allow there, the profile here takes the
other's id (`PlayerProfiles::become`): its saves, their backups and the sync record move to it, its
name and picture stay, and the two are linked and synced. Saves of a game on both stay a conflict
the player answers. It is offered only while the profile here has no link, and refused while a game
runs.

## Done between two openSUs (2026-12-23)

Two hidden openSUs on Fedora, paired by the code, each with a Player 1 of its own and a save on the
first: "Player 1 there is Player 1 here", Link, Allow there. Both files then hold one profile id,
each linked with the other, the save lies under the new id and the page reads Linked.
