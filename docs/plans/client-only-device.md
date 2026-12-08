---
id: 209
title: A device that only plays others' games: no sharing, no streaming off it
status: done
created: 2026-12-03
---

# A device that only plays others' games: no sharing, no streaming off it

Asked 2026-12-03 (ROG Ally): beyond the streaming permissions, streaming as a whole
should be a permission: the Ally should not appear as a remote library,
which makes no sense; it should only ever be a client, never a server, with a
setting that stops games being streamed from it

## To build

- A setting on each device, in Settings › LAN: whether other devices may play its games (stream
  them off it) and see it as a remote library. Off makes the device a client only: it still sees
  and plays paired devices' games, but lists none of its own to them, and refuses remote play
  and game starts from them.
- Turned off, the other devices stop showing it as a library (its games leave their shelves).

## Status

Built 2026-12-03: Settings › LAN › Share games here (`lanShareGames`). Off, `LanService::offerGames`
gives the node an empty listing, so peers' shelves empty on the next library news and
`/lan/play` finds no game to start. Shown on the Ally: off, fedora logged "bazzite lists 0 games"
(130 before). The Ally is left with it off.

Fixed the same day: fedora still kept bazzite's games as offline ones, because
`RemoteLibrary::update` took a host that listed no games for one that did not answer. The hosts
that answered now come with the games (`RemoteLibrary::Answers`); a host that answers with none
has none listed. Shown on fedora: with bazzite sharing nothing, Halls of Torment (only on bazzite)
is no game there.
