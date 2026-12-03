# A device that only plays others' games: no sharing, no streaming off it

Asked 2026-12-03 (ROG Ally): "We added streaming permissions and I think just streaming itself
overall should be a permission meaning like I don't want to have Ally show up as a remote library
even since it makes no sense, it should only be able to be a client and never a server so we can
add a settings to not let games being streamed off of it"

## To build

- A setting on each device, in Settings › LAN: whether other devices may play its games (stream
  them off it) and see it as a remote library. Off makes the device a client only: it still sees
  and plays paired devices' games, but lists none of its own to them, and refuses remote play
  and game starts from them.
- Turned off, the other devices stop showing it as a library (its games leave their shelves).

## Status

Not started.
