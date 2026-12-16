---
id: 283
title: Take over a game a guest started, here and from another device
status: done
created: 2026-12-15
updated: 2026-12-15
---

# Take over a game a guest started, here and from another device

Requested 2026-12-15 (Fedora): the player tried to take over, on the host itself, a game a remote
guest had started there. The only choice offered was Kick for the remote player, and kicking closed
the game. Both directions are wanted: a remote takeover (another device continues the game) and a
local takeover (the host's own player continues it at the host).

## What happened before

- A game started for a guest closes when its last guest leaves, and Kick is a leave
  (`docs/plans/remote-play-together.md`, Limits), so kicking the only guest ends the game.
- Continue here moves a seat between devices only when the profiles are linked
  (`docs/plans/remote-play-together.md`, Handoff); the host's own player has no way in.

## What the code did (read 2026-12-15)

- A game started for a guest is a normal launch here (`ShellApp::startLaunch`, `LaunchAudience::RemoteGuest`):
  the host's pads are held and each drives a virtual pad of its own, after the guest's, which
  is the first kept pad (`PadSource::seatPad`) and so player one. The game plays into the
  session's own PipeWire sink (`HostAudio`, `opensu.remote.<port>`), so the host hears nothing,
  and Gamescope gives it the guest's screen (`RemotePlay::playerScreen`, `GamePresentation::showOn`).
- Guide › Players lists each guest with Kick only. Kick ends the stream, frees the pad, and for a
  game started for a guest the last guest gone closes it (`GameLeftEmpty`).
- A paired device takes a seat over without a question when its profile is linked with the seat's,
  or, for the host's own seat, when the host lets it control games (`Peer::control`;
  `RemotePlay::continueSeat`). Any other device's Play on the running game asks to join as a new
  player (`waitFor`), never to take a seat. So an unlinked device has no path to take over the
  host's game: Play there only ever adds a player.

## Design

### Local takeover: Continue here on the host

- Guide › Players on the host leads with **Continue here** while a guest holds the player's seat:
  the guest a game was started for, or a device that took over the host's own seat. Held seats
  count: a dropped guest's seat is taken the same way. The row asks first ("<guest>'s stream ends
  and you play <game> here, as the same player"), verb Continue.
- `RemotePlay::continueHere` ends that guest's stream with "Continued on <this openSU>", as a
  device taking over does, and the seat stays: its pad, port and profile.
  - The host's own seat lent away: the pad is given back (`returnPad`), as before.
  - A game started for a guest: the seat's virtual pad is handed to the host's first pad
    (`PadSource::takeSeat`), which plays it in place of its own until the game ends, so the
    game keeps player one and the host's real pad is that player. The game becomes the player's
    own (`Hosted::forGuest` off): it no longer closes when the last guest leaves, the session's
    sink goes and the sound comes back to this computer's output (PipeWire moves streams whose
    target is gone to the default sink), and Gamescope gives the game this screen again
    (`playerScreen` is empty). With other guests in, the session goes on capturing this output's
    monitor (`HostAudio` with no sink), as for a game the player started here.
  - The saves stay the profile the game was started as.
- The guest sees "<game> on <host>: Continued on <host>" and is back in its shell.

### Remote takeover by a device whose profile is not linked

- A device whose profile is linked with a seat's, or one the host lets control its games, takes
  the seat without a question, as before.
- Any other paired device that presses Play on a game its host is playing gets the busy-host
  question with **Ask to continue it here** beside Ask to join it. Continue asks the host with
  `PlayChoice::takeOver` (`"takeOver": true` on `/lan/play`). The host answers `waiting` and asks
  its player "<device> asks to continue <game>" as a join is asked (Decline focused, 120 s, passed
  to the device the player plays from, `JoinAsk::takeOver`). Allowed, the device takes the
  player's seat at its next poll: the host's own seat by the lent pad, or the seat of the guest
  the game was started for, whose stream ends "Continued on <device>". It plays as the seat's
  profile; its own saves are not synced, as for a joined guest.
- A game started for an unlinked guest lists no profile in its seats (`playingAs`), so another
  device does not see it running and its Play asks to join; taking such a seat needs the guest's
  profile linked. Recorded as a limit, not built.

## Owners

- `gamepad::PadSource::takeSeat` (`EvdevPads`; `SdlPads` has no virtual pads and refuses): the
  first pad plays a given virtual pad until `release`.
- `stream::HostInput::seat`: the virtual pad a guest's seat plays.
- `app::RemotePlay`: `continueHere`, `seatThere` (the guest in the player's seat), the take-over
  ask (`Ask::takeOver`, `JoinQuestion::takeOver`).
- `app::GuideMenuController`: Players' Continue here.
- `app::TogetherQuestions`, `app::PassedAsks`: the take-over question's words.
- `app::BusyHost`: Ask to continue it here.
- `lan::wire::PlayChoice`, `PlayRequest`, `JoinAsk`: `takeOver`.

## Shown

Both on 2026-12-15 with a hidden host in the headless Gamescope fork and a hidden guest on this
machine, paired, the Game Boy test ROM (`tools/nat_lab/gb_rom.py`) in the built-in runner, and a
uinput pad linked into the host's `hidden-pads`. A hidden host runs the runner `--silent`, which
reads no pads, so which player a pad is was read at openSU's virtual pads (BTN_SOUTH on each
`opensu virtual pad` node) rather than in the game's picture.

- Local: the guest started the ROM there; its A reached its seat's pad (`event20`) and the host
  pad's A its own (`event22`). Guide › Players › Continue here: the guest's toast read "any core on
  Host: Continued on Host", the host logged "scratch takeover pad plays a guest's seat", the
  session's sink went ("the game's sound is unconnected") and "the player is on this screen"; the
  host pad's A then reached `event20` alone, and the runner ran on.
- Remote: the host played the ROM itself with control off for the guest. The guest's Play gave
  Ask to join it, Ask to continue it here and Cancel (frame); Ask to continue put "Let Guest take
  over?" on the host, Decline focused (frame); Let in, and the guest's A reached the host's seat's
  pad (`event21`) while the host pad's A reached nothing.

Between two machines on 2026-12-16: Fedora hosted (openSU 0.7.2-171, an ordinary run in a headless
Gamescope, the player's own files and pairing), and the Ally was the guest (a hidden run, its own
files). The two profiles are linked.

- Remote: Fedora played Final Fantasy Adventure (mGBA) itself. The Ally's Play on it took the
  host's seat without a question, as linked profiles do: Fedora logged "bazzite plays Final
  Fantasy Adventure here over remote play as Player 1", and the Ally showed the game streamed.
- Local: Fedora's Guide then listed Continue here and Kick bazzite. Continue here ended the Ally's
  stream (both logged "Continued on fedora"), Fedora logged "the player here takes its seat in
  Final Fantasy Adventure back from bazzite", and the Ally was back in its shell.

The unlinked device's Ask to continue it here is not yet shown between two machines: these two
profiles are linked, so the seat is taken without the question.
