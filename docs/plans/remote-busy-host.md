# Remote play by profile

Asked 2026-11-18: Fedora was already running The Legend of Zelda and the remote was locked out;
show the running game, with options to resume it, take it over remotely or close it, then: the goal is a
seamless remote experience for the same profile on another device, as if it were
local. Remote play together, where another profile joins the game, is an extra case, and
it should work even when both profiles are remote; things are profile based, and people on the same LAN with
different profiles count as friends who can discover a game and ask to join. Think of Steam's remote
play: nobody need be at the computer that runs the game.

## The rules

- A profile is a person; a device is only a screen. A profile linked with another on a paired
  openSU is the same person there.
- **The same profile, any device: as if it sat there.** Asking for the game it plays continues it
  here, the stream moving and the game going on where it is; closing it or playing another game
  closes it, saved first on a built-in core. Nobody is asked, on either side.
- **Another profile is a friend.** It sees the game playing there ("Playing <game>") and may ask
  to join it as the next player. The profile playing it is asked, on the device it plays on now:
  the computer's own screen, or the device it streams to. Let in, the friend plays from its own
  device. A friend cannot close or take over another profile's game.
- Both may be remote: the player on a phone streaming the game, the friend on a tablet asking.
- **Friends on the LAN.** A friend is anyone on the LAN with another profile, whose openSU can find
  the game and ask to join, without the two devices first being paired.

## State

- Built: the launcher says "Playing <game>" (`library::playingOn`, `Launcher::playing`).
- Built: asking for another game on a busy openSU asks on the device asking (`app/busy_host`). The
  same profile: Continue it here, Close it and play <game>, Cancel. Another profile: Ask to join it,
  Cancel.
- Built: the same profile continues it with no question (`RemotePlay::continueSeat`).
- Built: the same profile closes it with no question (`/lan/close`, `app/close_asks`); another
  profile is refused at the route (`LanListener::closeRoute`, 403) and never reaches the close.
- Built: the join question follows the player. While the player plays the game from another
  device (the seat of the player there, or of the guest a game was started for), the host passes a
  friend's ask to it (`RemotePlay::passAsks`, `/lan/join/ask`), which asks there (`PassedAsks`,
  `TogetherQuestions`) and answers back (`/lan/join/answer`, `RemotePlay::answeredThere`); nothing
  shows on the computer's own screen. An ask that cannot be passed, or whose player came back, is
  asked there. Shown between two nodes (`lan_node_test`); a session with a stream needs a Gamescope
  host, which the LAN lab does not have yet.
- Not built: friends without pairing. Today an openSU sees another's games only once the two are
  paired.

## Owners

- `lan/wire`: `CloseRequest`; the join question sent to the device playing and its answer.
- `app/close_asks`: the same profile's close.
- `app/remote_play`: takes a seat over, asks the profile playing to let a friend in.
- `app/together_questions`: asks on the computer's own screen; on the guest's when the player is
  remote.
- `app/busy_host`: the question on the asking device.

## Order

1. The rules above for the same profile, and the busy question. Shown with two hidden openSUs
   (`tools.nat_lab lan-busy`): another profile is offered Ask to join; after copying the host's
   profile, the same profile closes the host's game with nothing asked there.
2. The join question on the device the player plays on: the host passes a friend's ask to the
   guest holding the player's seat, which answers it. Left: a lab rig whose host runs in a nested
   Gamescope, to walk it with three openSUs.
3. Friends without pairing: a LAN openSU lists the games playing on others and asks to join one.

## Friends without pairing

What an unpaired openSU learns today is `GET /lan/hello` (id, name) and nothing else; every other
route needs a pairing, whose keys sign the requests and seal the stream. The design keeps that and
folds pairing into the join:

- The announcement's TXT record carries the title of the game playing there, if any, and whether
  it takes guests (`playing`, `joinable`): no ids, no profile, nothing an unpaired one can act on.
  An openSU that does not want to be seen playing turns it off in Settings › LAN.
- An unpaired openSU lists it on Home as "<name> is playing <game>", with **Ask to join**.
- Ask to join runs the pairing handshake (`/lan/pair`, the commitment and reveal) with a join
  flag and the game. The host does not show the pairing question: it shows "Let <name> join
  <game>?" to the player, wherever they play it (step 2's passing). Let in pairs the two as
  pairing would and admits the guest; Decline leaves them unpaired.
- A pairing made this way is a guest pairing: it lists nothing, shares no saves, ROMs or profiles,
  and ends with the session unless the player keeps it from the Players list in the Guide.

Its risk is the TXT record: anyone on the LAN can read what a computer plays, so it is on by
default only while a game takes guests.
